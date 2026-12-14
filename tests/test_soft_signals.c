/* Real worker threads, fake GPIO: test identity, conflicts and bounded stop. */
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "wiringPi.h"
#include "softPwm.h"
#include "softTone.h"
#include "softServo.h"

static atomic_int writes[1024];
static atomic_int highs[1024];
static atomic_int levels[1024];
static atomic_int fail_create;

int __real_pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
  if (atomic_exchange(&fail_create, 0))
    return EAGAIN;
  return __real_pthread_create(thread, attr, start, arg);
}

void pinMode(int pin, int mode)
{
  assert(pin >= 0 && pin < 1024 && mode == OUTPUT);
}

void digitalWrite(int pin, int value)
{
  assert(pin >= 0 && pin < 1024);
  atomic_fetch_add(&writes[pin], 1);
  if (value)
    atomic_fetch_add(&highs[pin], 1);
  atomic_store(&levels[pin], value);
}

void delayMicroseconds(unsigned int usec)
{
  struct timespec pause = {usec / 1000000, (long)(usec % 1000000) * 1000};
  nanosleep(&pause, NULL);
}

int main(void)
{
  alarm(10);
  assert(softPwmCreate(-1, 0, 100) == -1);
  assert(softToneCreate(1024) == -1);
  atomic_store(&fail_create, 1);
  assert(softPwmCreate(131, 0, 10) == -1 && errno == EAGAIN);
  assert(softPwmCreate(131, 5, 10) == 0);
  assert(softToneCreate(131) == -1 && errno == EBUSY);
  assert(softToneCreate(132) == 0);
  softToneWrite(132, 1000);
  usleep(20000);
  assert(atomic_load(&highs[131]) > 0);
  assert(atomic_load(&highs[132]) > 0);
  assert(atomic_load(&writes[3]) == 0 && atomic_load(&writes[4]) == 0);
  softPwmStop(131);
  softToneStop(132);
  int count = atomic_load(&writes[131]);
  usleep(5000);
  assert(atomic_load(&writes[131]) == count && atomic_load(&levels[131]) == LOW);
  assert(atomic_load(&levels[132]) == LOW);
  /* Stop must wake a worker even with a multi-second configured period. */
  assert(softPwmCreate(131, 500000, 500000) == 0);
  usleep(2000);
  struct timespec before, after;
  clock_gettime(CLOCK_MONOTONIC, &before);
  softPwmStop(131);
  clock_gettime(CLOCK_MONOTONIC, &after);
  assert((after.tv_sec - before.tv_sec) + (after.tv_nsec - before.tv_nsec) / 1e9 < 0.5);
  assert(softServoSetup(131, 131, -1, -1, -1, -1, -1, -1) == -1);
  assert(softServoSetup(131, 132, -1, -1, -1, -1, -1, -1) == 0);
  assert(softServoSetup(133, -1, -1, -1, -1, -1, -1, -1) == -1);
  softServoWrite(131, 700);
  usleep(25000);
  softServoStop();
  assert(atomic_load(&levels[131]) == LOW && atomic_load(&levels[132]) == LOW);
  assert(softToneCreate(131) == 0);
  softToneStop(131);
  softToneStop(131);
  puts("WIRINGOP_SOFT_SIGNALS_OK");
  return 0;
}
