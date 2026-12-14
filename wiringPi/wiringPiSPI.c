/*
 * wiringPiSPI.c:
 *	Simplified SPI access routines
 *	Copyright (c) 2012-2015 Gordon Henderson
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


#include <stdint.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

#include "wiringPiSPI.h"

/* RK3588 exposes buses 0..4. Reserve additional slots for other boards. */
enum { SPI_CHANNEL_COUNT = 16 };

struct spiState {
  int fd;
  uint32_t speed;
  pthread_mutex_t lock;
};

static struct spiState spiStates[SPI_CHANNEL_COUNT];
static pthread_once_t spiOnce = PTHREAD_ONCE_INIT;
static int spiInitError;

static void initializeSpi(void)
{
  int channel;
  for (channel = 0; channel < SPI_CHANNEL_COUNT; ++channel) {
    spiStates[channel].fd = -1;
    spiInitError = pthread_mutex_init(&spiStates[channel].lock, NULL);
    if (spiInitError != 0)
      return;
  }
}

static struct spiState *getState(int channel)
{
  if (channel < 0 || channel >= SPI_CHANNEL_COUNT) {
    errno = EINVAL;
    return NULL;
  }
  (void)pthread_once(&spiOnce, initializeSpi);
  if (spiInitError != 0) {
    errno = spiInitError;
    return NULL;
  }
  return &spiStates[channel];
}

int wiringPiSPIGetFd(int channel)
{
  struct spiState *state = getState(channel);
  int fd;
  if (state == NULL)
    return -1;
  (void)pthread_mutex_lock(&state->lock);
  fd = state->fd;
  (void)pthread_mutex_unlock(&state->lock);
  if (fd < 0)
    errno = EBADF;
  return fd;
}

int wiringPiSPIDataRW(int channel, unsigned char *data, int len)
{
  struct spiState *state = getState(channel);
  struct spi_ioc_transfer transfer = {0};
  int result, savedErrno;
  if (state == NULL)
    return -1;
  if (len < 0 || (len != 0 && data == NULL)) {
    errno = EINVAL;
    return -1;
  }
  (void)pthread_mutex_lock(&state->lock);
  if (state->fd < 0) {
    (void)pthread_mutex_unlock(&state->lock);
    errno = EBADF;
    return -1;
  }
  transfer.tx_buf = (uint64_t)(uintptr_t)data;
  transfer.rx_buf = (uint64_t)(uintptr_t)data;
  transfer.len = (uint32_t)len;
  transfer.speed_hz = state->speed;
  transfer.bits_per_word = 8;
  result = ioctl(state->fd, SPI_IOC_MESSAGE(1), &transfer);
  savedErrno = errno;
  (void)pthread_mutex_unlock(&state->lock);
  errno = savedErrno;
  return result;
}

int wiringPiSPIClose(int channel)
{
  struct spiState *state = getState(channel);
  int result = 0, savedErrno;
  if (state == NULL)
    return -1;
  (void)pthread_mutex_lock(&state->lock);
  if (state->fd >= 0) {
    result = close(state->fd);
    state->fd = -1;
  }
  savedErrno = errno;
  (void)pthread_mutex_unlock(&state->lock);
  errno = savedErrno;
  return result;
}

int wiringPiSPISetupMode(int channel, int port, int speed, int mode)
{
  struct spiState *state = getState(channel);
  char device[64];
  uint8_t bits = 8, spiMode;
  uint32_t hz;
  int fd, savedErrno, count;
  if (state == NULL)
    return -1;
  if (port < 0 || speed <= 0 || mode < 0 || mode > UINT8_MAX) {
    errno = EINVAL;
    return -1;
  }
  count = snprintf(device, sizeof(device), "/dev/spidev%d.%d", channel, port);
  if (count < 0 || (size_t)count >= sizeof(device)) {
    errno = ENAMETOOLONG;
    return -1;
  }
  hz = (uint32_t)speed;
  spiMode = (uint8_t)mode;
  fd = open(device, O_RDWR | O_CLOEXEC);
  if (fd < 0)
    return -1;
  if (ioctl(fd, SPI_IOC_WR_MODE, &spiMode) < 0 ||
      ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
      ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &hz) < 0) {
    savedErrno = errno;
    (void)close(fd);
    errno = savedErrno;
    return -1;
  }
  (void)pthread_mutex_lock(&state->lock);
  if (state->fd >= 0)
    (void)close(state->fd);
  state->fd = fd;
  state->speed = hz;
  (void)pthread_mutex_unlock(&state->lock);
  return fd;
}

int wiringPiSPISetup(int channel, int speed)
{
  return wiringPiSPISetupMode(channel, 0, speed, 0);
}
