/*
 * softPwm.c:
 *	Provide many channels of software driven PWM.
 *	Copyright (c) 2012-2017 Gordon Henderson
 ***********************************************************************
 * This file is part of wiringPi:
 *	https://projects.drogon.net/raspberry-pi/wiringpi/
 *
 *    wiringPi is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU Lesser General Public License as
 *    published by the Free Software Foundation, either version 3 of the
 *    License, or (at your option) any later version.
 *
 *    wiringPi is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU Lesser General Public License for more details.
 *
 *    You should have received a copy of the GNU Lesser General Public
 *    License along with wiringPi.
 *    If not, see <http://www.gnu.org/licenses/>.
 ***********************************************************************
 */

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include "wiringPi.h"
#include "softPwm.h"

enum { WAVE_PINS = 1024, WAVE_PWM = 1, WAVE_TONE = 2, WAVE_SERVO = 3 };
struct wave {
  pthread_t thread;
  pthread_mutex_t wait_lock;
  pthread_cond_t changed;
  atomic_int value;
  atomic_int stop;
  int pin, kind, period, active;
};
static struct wave waves[WAVE_PINS];
static pthread_mutex_t waves_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t waves_once = PTHREAD_ONCE_INIT;

static void wave_init(void)
{
  pthread_condattr_t attr;
  pthread_condattr_init(&attr);
  pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
  for (int pin = 0; pin < WAVE_PINS; ++pin) {
    waves[pin].pin = pin;
    pthread_mutex_init(&waves[pin].wait_lock, NULL);
    pthread_cond_init(&waves[pin].changed, &attr);
  }
  pthread_condattr_destroy(&attr);
}

static int wave_wait(struct wave *wave, int usec)
{
  struct timespec deadline;
  if (atomic_load(&wave->stop))
    return 0;
  if (usec <= 100) {
    if (usec > 0)
      delayMicroseconds((unsigned int)usec);
    return !atomic_load(&wave->stop);
  }
  clock_gettime(CLOCK_MONOTONIC, &deadline);
  deadline.tv_sec += usec / 1000000;
  deadline.tv_nsec += (long)(usec % 1000000) * 1000;
  if (deadline.tv_nsec >= 1000000000) {
    ++deadline.tv_sec;
    deadline.tv_nsec -= 1000000000;
  }
  pthread_mutex_lock(&wave->wait_lock);
  while (!atomic_load(&wave->stop)) {
    int result = pthread_cond_timedwait(&wave->changed, &wave->wait_lock, &deadline);
    if (result != 0)
      break;
  }
  pthread_mutex_unlock(&wave->wait_lock);
  return !atomic_load(&wave->stop);
}

static void *wave_thread(void *arg)
{
  struct wave *wave = arg;
  while (!atomic_load(&wave->stop)) {
    int value = atomic_load(&wave->value);
    int mark, space;
    if (wave->kind == WAVE_TONE) {
      if (value == 0) {
        digitalWrite(wave->pin, LOW);
        if (!wave_wait(wave, 1000))
          break;
        continue;
      }
      mark = space = 500000 / value;
    } else if (wave->kind == WAVE_SERVO) {
      mark = value;
      space = wave->period - value;
    } else {
      mark = value * 100;
      space = (wave->period - value) * 100;
    }
    if (mark > 0) {
      digitalWrite(wave->pin, HIGH);
      if (!wave_wait(wave, mark))
        break;
    }
    if (space > 0) {
      digitalWrite(wave->pin, LOW);
      if (!wave_wait(wave, space))
        break;
    }
  }
  return NULL;
}

/* Internal shared API; not part of the public header surface. */
int _wiringPiWaveCreate(int pin, int kind, int value, int period)
{
  struct wave *wave;
  int result;
  if (pin < 0 || pin >= WAVE_PINS || kind < WAVE_PWM || kind > WAVE_SERVO
      || period <= 0 || period > INT_MAX / 100 || value < 0 || value > period) {
    errno = EINVAL;
    return -1;
  }
  pthread_once(&waves_once, wave_init);
  pthread_mutex_lock(&waves_lock);
  wave = &waves[pin];
  if (wave->active) {
    pthread_mutex_unlock(&waves_lock);
    errno = EBUSY;
    return -1;
  }
  wave->kind = kind;
  wave->period = period;
  atomic_store(&wave->value, value);
  atomic_store(&wave->stop, 0);
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
  result = pthread_create(&wave->thread, NULL, wave_thread, wave);
  if (result == 0)
    wave->active = 1;
  pthread_mutex_unlock(&waves_lock);
  if (result != 0) {
    errno = result;
    return -1;
  }
  return 0;
}

void _wiringPiWaveWrite(int pin, int kind, int value)
{
  if (pin < 0 || pin >= WAVE_PINS) {
    errno = EINVAL;
    return;
  }
  pthread_mutex_lock(&waves_lock);
  if (waves[pin].active && waves[pin].kind == kind) {
    if (value < 0)
      value = 0;
    if (value > waves[pin].period)
      value = waves[pin].period;
    atomic_store(&waves[pin].value, value);
  } else {
    errno = EINVAL;
  }
  pthread_mutex_unlock(&waves_lock);
}

void _wiringPiWaveStop(int pin, int kind)
{
  struct wave *wave;
  if (pin < 0 || pin >= WAVE_PINS) {
    errno = EINVAL;
    return;
  }
  pthread_mutex_lock(&waves_lock);
  wave = &waves[pin];
  if (wave->active && wave->kind == kind) {
    pthread_mutex_lock(&wave->wait_lock);
    atomic_store(&wave->stop, 1);
    pthread_cond_signal(&wave->changed);
    pthread_mutex_unlock(&wave->wait_lock);
    pthread_join(wave->thread, NULL);
    wave->active = 0;
    digitalWrite(pin, LOW);
  }
  pthread_mutex_unlock(&waves_lock);
}

int softPwmCreate(int pin, int initialValue, int pwmRange)
{
  if (initialValue < 0)
    initialValue = 0;
  if (initialValue > pwmRange)
    initialValue = pwmRange;
  return _wiringPiWaveCreate(pin, WAVE_PWM, initialValue, pwmRange);
}

void softPwmWrite(int pin, int value)
{
  _wiringPiWaveWrite(pin, WAVE_PWM, value);
}

void softPwmStop(int pin)
{
  _wiringPiWaveStop(pin, WAVE_PWM);
}
