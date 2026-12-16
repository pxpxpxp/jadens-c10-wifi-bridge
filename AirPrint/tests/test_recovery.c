#include "c10_recovery.h"
#include <assert.h>
int main(void) {
    c10_recovery_t s={0};
    assert(c10_recovery_usable(&s));
    c10_recovery_end(&s); // canceled during rasterization; no bytes sent.
    assert(c10_recovery_usable(&s));
    for (int i=0;i<100;i++) {
        c10_recovery_submitting(&s);
        c10_recovery_flushed(&s);
        c10_recovery_end(&s);
        assert(c10_recovery_usable(&s));
    }
    c10_recovery_submitting(&s); // interrupted USB writes, including timeout.
    c10_recovery_end(&s);
    assert(!c10_recovery_usable(&s));
    c10_recovery_submitting(&s);
    c10_recovery_flushed(&s); // never clear lock without reboot.
    c10_recovery_end(&s);
    assert(!c10_recovery_usable(&s));
}
