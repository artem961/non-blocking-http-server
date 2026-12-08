#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "blocking_handler.h"
#include "coroed/api/task.h"
#include "non_blocking_handler.h"

static int open_listener(void);

int main(int argc, char** argv) {
  task_body handler = blocking_client_task;
  bool thread_per_request = argc == 2 && strcmp(argv[1], "--thread-per-request") == 0;
  if (argc == 2 && strcmp(argv[1], "--non-blocking") == 0) {
    handler = non_blocking_client_task;
  } else if (argc != 1 && !thread_per_request) {
    fprintf(stderr, "Usage: %s [--non-blocking | --thread-per-request]\n", argv[0]);
    return 1;
  }

  int listener = open_listener();
  if (listener < 0) {
    return 1;
  }

  pthread_attr_t thread_attr;
  if (thread_per_request) {
    int error = pthread_attr_init(&thread_attr);
    if (error == 0) {
      error = pthread_attr_setdetachstate(&thread_attr, PTHREAD_CREATE_DETACHED);
      if (error != 0) {
        pthread_attr_destroy(&thread_attr);
      }
    }
    if (error != 0) {
      fprintf(stderr, "pthread attributes: %s\n", strerror(error));
      close(listener);
      return 1;
    }
  } else {
    tasks_init();
    tasks_start();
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

    void* argument = (void*)(intptr_t)client;
    if (thread_per_request) {
      pthread_t thread;
      int error = pthread_create(&thread, &thread_attr, blocking_client_thread, argument);
      if (error != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        close(client);
      }
    } else {
      tasks_submit_wait(handler, argument);
    }
  }

  if (thread_per_request) {
    pthread_attr_destroy(&thread_attr);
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
