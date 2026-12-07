#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static int open_listener(void);
static void handle_client(int client);

int main(void) {
  int listener = open_listener();
  if (listener < 0) {
    return 1;
  }

  for (;;) {
    int client = accept(listener, NULL, NULL);
    if (client < 0) {
      if (errno == EINTR) {
        continue;
      }
      perror("accept error");
      break;
    }

    handle_client(client);
    close(client);
  }

  close(listener);
  return 1;
}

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
