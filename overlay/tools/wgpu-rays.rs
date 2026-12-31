//! Blood addition: hardware ray structures for the C side.
//!
//! wgpu-core can build and bind ray tracing structures; wgpu.h has no entry
//! points for them yet. These few functions expose just what a path tracer
//! needs. Names start with `bsRay` so they never clash with wgpu.h.
use crate::{
    conv::map_bind_group_entry,
    *,
};
use wgc::ray_tracing as rt;

pub(crate) const SCENES_PER_STAGE: u32 = 64;

pub struct BsRayMesh {
    context: Arc<Context>,
    id: id::BlasId,
    size: wgt::BlasTriangleGeometrySizeDescriptor,
}
impl Drop for BsRayMesh {
    fn drop(&mut self) {
        self.context.blas_drop(self.id);
    }
}
pub struct BsRayScene {
    context: Arc<Context>,
    id: id::TlasId,
}
impl Drop for BsRayScene {
    fn drop(&mut self) {
        self.context.tlas_drop(self.id);
    }
}

#[repr(C)]
pub struct BsRayMeshBuild {
    pub mesh: *const BsRayMesh,
    pub first_index: u32,
    pub reserved: u32,
}
#[repr(C)]
pub struct BsRayInstance {
    pub transform: [f32; 12],
    pub mesh: *const BsRayMesh,
    pub custom: u32,
    pub mask: u32,
}
#[repr(C)]
pub struct BsRaySceneBuild {
    pub scene: *const BsRayScene,
    pub instances: *const BsRayInstance,
    pub count: usize,
}

/// 1 if the adapter can trace rays in a compute shader.
#[no_mangle]
pub unsafe extern "C" fn bsRaySupported(adapter: native::WGPUAdapter) -> u32 {
    let adapter = adapter.as_ref().expect("invalid adapter");
    let query = adapter
        .context
        .adapter_features(adapter.id)
        .contains(wgt::Features::EXPERIMENTAL_RAY_QUERY);
    let scenes = adapter
        .context
        .adapter_limits(adapter.id)
        .max_acceleration_structures_per_shader_stage;
    (query && scenes >= SCENES_PER_STAGE) as u32
}

/// Triangles only: positions are the first 12 bytes of each vertex, u32 indices.
#[no_mangle]
pub unsafe extern "C" fn bsRayMeshCreate(
    device: native::WGPUDevice,
    vertex_count: u32,
    index_count: u32,
    opaque: u32,
) -> *const BsRayMesh {
    let device = device.as_ref().expect("invalid device");
    let size = wgt::BlasTriangleGeometrySizeDescriptor {
        vertex_format: wgt::VertexFormat::Float32x3,
        vertex_count,
        index_format: Some(wgt::IndexFormat::Uint32),
        index_count: Some(index_count),
        flags: if opaque != 0 {
            wgt::AccelerationStructureGeometryFlags::OPAQUE
        } else {
            wgt::AccelerationStructureGeometryFlags::NO_DUPLICATE_ANY_HIT_INVOCATION
        },
    };
    let desc = wgc::resource::BlasDescriptor {
        label: None,
        flags: wgt::AccelerationStructureFlags::PREFER_FAST_TRACE,
        update_mode: wgt::AccelerationStructureUpdateMode::Build,
    };
    let (id, _, error) = device.context.device_create_blas(
        device.id,
        &desc,
        wgt::BlasGeometrySizeDescriptors::Triangles {
            descriptors: vec![size.clone()],
        },
        None,
    );
    if let Some(cause) = error {
        handle_error(&device.error_sink, cause, None, "bsRayMeshCreate");
        device.context.blas_drop(id);
        return std::ptr::null();
    }
    Box::into_raw(Box::new(BsRayMesh {
        context: device.context.clone(),
        id,
        size,
    }))
}
#[no_mangle]
pub unsafe extern "C" fn bsRayMeshRelease(mesh: *mut BsRayMesh) {
    if !mesh.is_null() {
        drop(Box::from_raw(mesh));
    }
}

#[no_mangle]
pub unsafe extern "C" fn bsRaySceneCreate(
    device: native::WGPUDevice,
    max_instances: u32,
) -> *const BsRayScene {
    let device = device.as_ref().expect("invalid device");
    let desc = wgc::resource::TlasDescriptor {
        label: None,
        max_instances,
        flags: wgt::AccelerationStructureFlags::PREFER_FAST_TRACE,
        update_mode: wgt::AccelerationStructureUpdateMode::Build,
    };
    let (id, error) = device.context.device_create_tlas(device.id, &desc, None);
    if let Some(cause) = error {
        handle_error(&device.error_sink, cause, None, "bsRaySceneCreate");
        device.context.tlas_drop(id);
        return std::ptr::null();
    }
    Box::into_raw(Box::new(BsRayScene {
        context: device.context.clone(),
        id,
    }))
}
#[no_mangle]
pub unsafe extern "C" fn bsRaySceneRelease(scene: *mut BsRayScene) {
    if !scene.is_null() {
        drop(Box::from_raw(scene));
    }
}

/// Records the build of meshes, then scenes. All meshes share one vertex and
/// one index buffer (both created with usage bit 1<<10, "BLAS input").
#[no_mangle]
pub unsafe extern "C" fn bsRayBuild(
    encoder: native::WGPUCommandEncoder,
    vertices: native::WGPUBuffer,
    vertex_stride: u64,
    indices: native::WGPUBuffer,
    meshes: *const BsRayMeshBuild,
    mesh_count: usize,
    scenes: *const BsRaySceneBuild,
    scene_count: usize,
) -> u32 {
    let encoder = encoder.as_ref().expect("invalid command encoder");
    let buffers = if mesh_count > 0 {
        Some((
            vertices.as_ref().expect("invalid vertex buffer").id,
            indices.as_ref().expect("invalid index buffer").id,
        ))
    } else {
        None
    };
    let blas = make_slice(meshes, mesh_count).iter().map(|m| {
        let mesh = m.mesh.as_ref().expect("invalid ray mesh");
        let (vb, ib) = buffers.unwrap();
        rt::BlasBuildEntry {
            blas_id: mesh.id,
            geometries: rt::BlasGeometries::TriangleGeometries(Box::new(std::iter::once(
                rt::BlasTriangleGeometry {
                    size: &mesh.size,
                    vertex_buffer: vb,
                    index_buffer: Some(ib),
                    transform_buffer: None,
                    first_vertex: 0,
                    vertex_stride,
                    first_index: Some(m.first_index),
                    transform_buffer_offset: None,
                },
            ))),
        }
    });
    let tlas = make_slice(scenes, scene_count).iter().map(|s| rt::TlasPackage {
        tlas_id: s.scene.as_ref().expect("invalid ray scene").id,
        instances: Box::new(make_slice(s.instances, s.count).iter().map(|i| {
            i.mesh.as_ref().map(|mesh| rt::TlasInstance {
                blas_id: mesh.id,
                transform: &i.transform,
                custom_data: i.custom,
                mask: i.mask as u8,
            })
        })),
        lowest_unmodified: s.count as u32,
    });
    if let Err(cause) = encoder
        .context
        .command_encoder_build_acceleration_structures(encoder.id, blas, tlas)
    {
        handle_error(&encoder.error_sink, cause, None, "bsRayBuild");
        return 0;
    }
    1
}

/// wgpuDeviceCreateBindGroup plus ray scenes at first_binding, first_binding+1, ...
#[no_mangle]
pub unsafe extern "C" fn bsRayCreateBindGroup(
    device: native::WGPUDevice,
    descriptor: Option<&native::WGPUBindGroupDescriptor>,
    first_binding: u32,
    scenes: *const *const BsRayScene,
    scene_count: usize,
) -> native::WGPUBindGroup {
    let device = device.as_ref().expect("invalid device");
    let descriptor = descriptor.expect("invalid descriptor");
    let mut entries = make_slice(descriptor.entries, descriptor.entryCount)
        .iter()
        .map(|entry| map_bind_group_entry(entry, None))
        .collect::<Vec<_>>();
    for (j, scene) in make_slice(scenes, scene_count).iter().enumerate() {
        entries.push(wgc::binding_model::BindGroupEntry {
            binding: first_binding + j as u32,
            resource: wgc::binding_model::BindingResource::AccelerationStructure(
                scene.as_ref().expect("invalid ray scene").id,
            ),
        });
    }
    let desc = wgc::binding_model::BindGroupDescriptor {
        label: None,
        layout: descriptor.layout.as_ref().expect("invalid layout").id,
        entries: Cow::Borrowed(&entries),
    };
    let (id, error) = device
        .context
        .device_create_bind_group(device.id, &desc, None);
    if let Some(cause) = error {
        handle_error(&device.error_sink, cause, None, "bsRayCreateBindGroup");
    }
    Arc::into_raw(Arc::new(WGPUBindGroupImpl {
        context: device.context.clone(),
        id,
    }))
}
