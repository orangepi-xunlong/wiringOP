/* Real POSIX PTY, no board: pending cancellation and first-block semantics. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "wiringSerial.h"

static serialContext *context;
static ssize_t result;

static void *blocked(void *unused)
{
  char data[8];
  (void)unused;
  result = serialContextReadSome(context, data, sizeof(data), -1);
  return NULL;
}

int main(void)
{
  alarm(10);
  int master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
  assert(master >= 0 && grantpt(master) == 0 && unlockpt(master) == 0);
  serialConfig config;
  serialConfigInit(&config);
  context = serialContextOpen(ptsname(master), &config);
  assert(context != NULL);
  char data[16];
  assert(write(master, "abc", 3) == 3);
  assert(serialContextReadSome(context, data, sizeof(data), 1000) == 3);
  assert(memcmp(data, "abc", 3) == 0);
  assert(serialContextCancelRead(context) == 0);
  assert(serialContextReadSome(context, data, sizeof(data), -1) == 0);
  assert(write(master, "x", 1) == 1);
  assert(serialContextReadSome(context, data, sizeof(data), 1000) == 1 && data[0] == 'x');
  pthread_t thread;
  assert(pthread_create(&thread, NULL, blocked, NULL) == 0);
  usleep(20000);
  assert(serialContextCancelRead(context) == 0);
  assert(pthread_join(thread, NULL) == 0 && result == 0);
  assert(serialContextReadSome(context, data, sizeof(data), 0) == 0);
  assert(serialContextReadSome(context, NULL, 1, 0) == -1);
  assert(serialContextCancelRead(context) == 0);
  assert(serialContextRead(context, data, sizeof(data), -1, -1) == 0);
  assert(write(master, "R", 1) == 1);
  assert(serialContextRead(context, data, 1, 1000, -1) == 1 && data[0] == 'R');
  assert(serialContextCancelWrite(context) == 0);
  errno = 0;
  assert(serialContextWrite(context, "W", 1, 1000) == 0 && errno == ECANCELED);
  assert(read(master, data, sizeof(data)) == 1 && data[0] == 'W');
  assert(serialContextWrite(context, "N", 1, 1000) == 1);
  assert(read(master, data, sizeof(data)) == 1 && data[0] == 'N');
  assert(serialContextCancelWrite(context) == 0);
  assert(serialContextWrite(context, "Z", 1, 0) == 1);
  assert(read(master, data, sizeof(data)) == 1 && data[0] == 'Z');
  errno = 0;
  assert(serialContextWrite(context, "C", 1, 1000) == 0 && errno == ECANCELED);
  assert(read(master, data, sizeof(data)) == 1 && data[0] == 'C');
  serialContextClose(context);
  close(master);
  puts("WIRINGOP_UART_READ_SOME_OK");
  return 0;
}
