#include "blocking_handler.h"

#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>

#include "coroed/api/task.h"
#include "http_handler.h"

static ssize_t read_client(struct task* task, int client, void* buffer, size_t size) {
  (void)task;
  return recv(client, buffer, size, 0);
}

static ssize_t write_client(struct task* task, int client, const void* buffer, size_t size) {
  (void)task;
  return send(client, buffer, size, MSG_NOSIGNAL);
}

static void handle_client(struct task* task, void* argument) {
  int client = (int)(intptr_t)argument;
  http_handle_client(task, client, read_client, write_client);
  close(client);
}

TASK_DEFINE(blocking_client_task, void, argument) {
  handle_client(__self, argument);
}

void* blocking_client_thread(void* argument) {
  handle_client(NULL, argument);
  return NULL;
}
