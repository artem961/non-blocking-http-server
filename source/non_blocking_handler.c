#include "non_blocking_handler.h"

#include <errno.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>

#include "coroed/api/task.h"
#include "http_handler.h"

static ssize_t read_client(struct task* task, int client, void* buffer, size_t size) {
  for (;;) {
    ssize_t n = recv(client, buffer, size, MSG_DONTWAIT);
    if (n >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return n;
    }
    if (task_wait_readable(task, client) < 0) {
      return -1;
    }
  }
}

static ssize_t write_client(struct task* task, int client, const void* buffer, size_t size) {
  for (;;) {
    ssize_t n = send(client, buffer, size, MSG_DONTWAIT | MSG_NOSIGNAL);
    if (n >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return n;
    }
    if (task_wait_writable(task, client) < 0) {
      return -1;
    }
  }
}

TASK_DEFINE(non_blocking_client_task, void, argument) {
  int client = (int)(intptr_t)argument;
  http_handle_client(__self, client, read_client, write_client);
  close(client);
}
