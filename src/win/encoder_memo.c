// Which card encoders opened at which size, so a process probes each one once.
// Blood has no process-wide state; the first render pays for the probe.
#include <windows.h>
#include <stdint.h>
#include <string.h>

enum { MEMO_SLOTS = 32, MEMO_KEY = 64 };
static SRWLOCK memo_lock = SRWLOCK_INIT;
static struct { char key[MEMO_KEY]; uint64_t state; } memo[MEMO_SLOTS];
static unsigned memo_count;

// state 0 reads. 1 stores "opens", 2 stores "does not open". Returns the
// remembered state, or 0 when this encoder has not been probed yet.
uint64_t bloodshot_encoder_memo(const uint8_t *key, uint64_t len, uint64_t state) {
  if (!key || !len || len >= MEMO_KEY || state > 2) return 0;
  uint64_t found = 0;
  AcquireSRWLockExclusive(&memo_lock);
  unsigned i = 0;
  while (i < memo_count && (strlen(memo[i].key) != len || memcmp(memo[i].key, key, len))) i++;
  if (state && i < MEMO_SLOTS) {
    if (i == memo_count) {
      memcpy(memo[i].key, key, len);
      memo[i].key[len] = 0;
      memo_count++;
    }
    memo[i].state = state;
  }
  if (i < memo_count) found = memo[i].state;
  ReleaseSRWLockExclusive(&memo_lock);
  return found;
}
