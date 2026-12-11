#include "kernel/types.h"
#include "user/user.h"

#define NTHREAD 8
#define STACKSIZE 8192

struct context {
  uint64 ra;
  uint64 sp;
  uint64 s[12];
};

struct thread {
  struct context context;
  enum { UNUSED, RUNNABLE, EXITED } state;
  uint64 generation;
  void (*fn)(void *);
  void *arg;
};

static struct thread threads[NTHREAD];
static char stacks[NTHREAD - 1][STACKSIZE] __attribute__((aligned(16)));
static int current;

void thread_switch(struct context *old, struct context *next);

void
thread_init(void)
{
  threads[0].state = RUNNABLE;
}

int
thread_self(void)
{
  return current;
}

static void
thread_start(void)
{
  threads[current].fn(threads[current].arg);
  thread_exit();
}

int
thread_create(void (*fn)(void *), void *arg)
{
  for (int i = 1; i < NTHREAD; i++) {
    struct thread *t = &threads[i];
    if (t->state != UNUSED)
      continue;
    t->context = (struct context){
      .ra = (uint64)thread_start,
      .sp = (uint64)(stacks[i - 1] + STACKSIZE),
    };
    t->fn = fn;
    t->arg = arg;
    t->generation++;
    t->state = RUNNABLE;
    return i;
  }
  return -1;
}

void
thread_yield(void)
{
  int old = current;
  for (int step = 1; step < NTHREAD; step++) {
    int next = (old + step) % NTHREAD;
    if (threads[next].state == RUNNABLE) {
      current = next;
      thread_switch(&threads[old].context, &threads[next].context);
      return;
    }
  }
}

void
thread_exit(void)
{
  threads[current].state = EXITED;
  thread_yield();
  exit(0);
}

int
thread_join(int tid)
{
  if (tid < 0 || tid >= NTHREAD || tid == current)
    return -1;
  struct thread *t = &threads[tid];
  uint64 generation = t->generation;
  while (t->generation == generation && t->state == RUNNABLE)
    thread_yield();
  if (t->generation != generation || t->state != EXITED)
    return -1;
  t->state = UNUSED;
  return 0;
}

void
mutex_lock(struct mutex *m)
{
  while (__sync_lock_test_and_set(&m->locked, 1))
    thread_yield();
}

void
mutex_unlock(struct mutex *m)
{
  __sync_lock_release(&m->locked);
}
