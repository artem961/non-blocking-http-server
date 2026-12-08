#include "blocking_handler.h"

#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "coroed/api/task.h"

static void handle_client(int client) {
  char request[4096];
  ssize_t received = recv(client, request, sizeof(request), 0);
  if (received < 0) {
    perror("recv error");
    return;
  }
  if (received == 0) {
    return;
  }

  const char response[] = "HTTP/1.1 200 OK\r\n"
                          "Content-Type: text/plain\r\n"
                          "Content-Length: 6\r\n"
                          "Connection: close\r\n"
                          "\r\n"
                          "Hello\n";
  ssize_t sent = send(client, response, sizeof(response) - 1, MSG_NOSIGNAL);
  if (sent < 0) {
    perror("send error");
  } else if (sent != sizeof(response) - 1) {
    fputs("send error: incomplete response\n", stderr);
  }
}

TASK_DEFINE(blocking_client_task, void, argument) {
  (void)__self;
  int client = (int)(intptr_t)argument;
  handle_client(client);
  close(client);
}
