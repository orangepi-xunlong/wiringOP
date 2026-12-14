/*
 * softServo.c:
 *	Provide N channels of software driven PWM suitable for RC
 *	servo motors.
 *	Copyright (c) 2012 Gordon Henderson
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
#include <pthread.h>
#include "softServo.h"
extern int _wiringPiWaveCreate(int pin, int kind, int value, int period);
extern void _wiringPiWaveWrite(int pin, int kind, int value);
extern void _wiringPiWaveStop(int pin, int kind);

static int servo_pins[8] = {-1,-1,-1,-1,-1,-1,-1,-1};
static pthread_mutex_t servo_lock = PTHREAD_MUTEX_INITIALIZER;

void softServoStop(void)
{
  pthread_mutex_lock(&servo_lock);
  for (int i = 0; i < 8; ++i) {
    if (servo_pins[i] >= 0)
      _wiringPiWaveStop(servo_pins[i], 3);
    servo_pins[i] = -1;
  }
  pthread_mutex_unlock(&servo_lock);
}

void softServoWrite(int pin, int value)
{
  if (value < -250)
    value = -250;
  if (value > 1250)
    value = 1250;
  pthread_mutex_lock(&servo_lock);
  for (int i = 0; i < 8; ++i)
    if (servo_pins[i] == pin)
      _wiringPiWaveWrite(pin, 3, value + 1000);
  pthread_mutex_unlock(&servo_lock);
}

int softServoSetup(int p0, int p1, int p2, int p3, int p4, int p5, int p6, int p7)
{
  int requested[8] = {p0,p1,p2,p3,p4,p5,p6,p7};
  pthread_mutex_lock(&servo_lock);
  for (int i = 0; i < 8; ++i) {
    if (servo_pins[i] >= 0) {
      pthread_mutex_unlock(&servo_lock);
      errno = EBUSY;
      return -1;
    }
    if (requested[i] < -1 || requested[i] >= 1024) {
      pthread_mutex_unlock(&servo_lock);
      errno = EINVAL;
      return -1;
    }
    for (int j = 0; j < i; ++j) {
      if (requested[i] >= 0 && requested[j] == requested[i]) {
        pthread_mutex_unlock(&servo_lock);
        errno = EINVAL;
        return -1;
      }
    }
  }
  for (int i = 0; i < 8; ++i) {
    if (requested[i] >= 0 && _wiringPiWaveCreate(requested[i], 3, 1500, 20000) < 0) {
      int saved_errno = errno;
      for (int j = 0; j < i; ++j)
        if (requested[j] >= 0)
          _wiringPiWaveStop(requested[j], 3);
      pthread_mutex_unlock(&servo_lock);
      errno = saved_errno;
      return -1;
    }
  }
  for (int i = 0; i < 8; ++i)
    servo_pins[i] = requested[i];
  pthread_mutex_unlock(&servo_lock);
  return 0;
}
