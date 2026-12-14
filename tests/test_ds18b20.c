/* DS18B20 parsing is tested with ordinary temporary files, no GPIO or sensor. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../wiringPi/ds18b20.c"

struct wiringPiNodeStruct *wiringPiNewNode(int pinBase, int numPins)
{
  (void)pinBase;
  (void)numPins;
  return NULL;
}

static int sample(const char *data, size_t length)
{
  struct wiringPiNodeStruct node = {0};
  FILE *file = tmpfile();
  int result;
  assert(file != NULL);
  assert(fwrite(data, 1, length, file) == length);
  assert(fflush(file) == 0);
  node.fd = fileno(file);
  node.pinBase = 64;
  result = myAnalogRead(&node, 64);
  assert(fclose(file) == 0);
  return result;
}

int main(void)
{
  char full[4096];
  assert(sample("YES\nt=25050\n", strlen("YES\nt=25050\n")) == 251);
  assert(sample("YES\nt=-25050\n", strlen("YES\nt=-25050\n")) == -251);
  assert(sample("YES\nt=0", strlen("YES\nt=0")) == 0);
  assert(sample("YES\nt=invalid", strlen("YES\nt=invalid")) == -9996);
  assert(sample("YES\nt=99999999999999999999999999999999999999", strlen("YES\nt=99999999999999999999999999999999999999")) == -9996);
  assert(sample("YES without temperature", strlen("YES without temperature")) == -9996);
  assert(sample("", 0) == -9998);
  memset(full, 'x', sizeof(full));
  assert(sample(full, sizeof(full)) == -9997);
  memcpy(full, "YES\nt=15000\n", strlen("YES\nt=15000\n"));
  assert(sample(full, sizeof(full)) == 150);
  puts("WIRINGOP_DS18B20_PARSER_OK");
  return 0;
}
