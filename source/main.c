#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "blocking_handler.h"
#include "coroed/api/task.h"

static int open_listener(void);

int main(void) {
  int listener = open_listener();
  if (listener < 0) {
    return 1;
  }

  tasks_init();
  tasks_start();

  for (;;) {
    int client = accept(listener, NULL, NULL);
    if (client < 0) {
      if (errno == EINTR) {
        continue;
      }
      perror("accept error");
      break;
    }

    tasks_submit_wait(blocking_client_task, (void*)(intptr_t)client);
  }

  close(listener);
  return 1;
}

static int open_listener(void) {
  int listener = socket(AF_INET, SOCK_STREAM, 0);
  if (listener < 0) {
    perror("socket error");
    return -1;
  }

  int reuse_address = 1;
  if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse_address, sizeof(reuse_address)) < 0) {
    perror("setsockopt error");
    close(listener);
    return -1;
  }

  struct sockaddr_in address = {
      .sin_family = AF_INET,
      .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
      .sin_port = htons(8080),
  };
  if (bind(listener, (struct sockaddr*)&address, sizeof(address)) < 0) {
    perror("bind error");
    close(listener);
    return -1;
  }
  if (listen(listener, 1) < 0) {
    perror("listen error");
    close(listener);
    return -1;
  }

  return listener;
}
