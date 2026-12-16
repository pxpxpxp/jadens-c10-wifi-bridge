#pragma once
#include <stdbool.h>
// Owned by the printing task. Never resume a partially delivered TSPL page.
typedef struct { bool pending, locked; } c10_recovery_t;
static inline bool c10_recovery_usable(const c10_recovery_t *s)
{ return !s->locked; }
static inline void c10_recovery_submitting(c10_recovery_t *s)
{ s->pending = true; }
static inline void c10_recovery_flushed(c10_recovery_t *s)
{ s->pending = false; }
static inline void c10_recovery_end(c10_recovery_t *s)
{ if (s->pending) s->locked = true; s->pending = false; }
