#include "http_handler.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* read_name(struct task* task, int client, char* request, size_t capacity,
                       http_read read_client) {
  size_t used = 0;
  while (used < capacity - 1) {
    ssize_t received = read_client(task, client, request + used, capacity - 1 - used);
    if (received < 0 && errno == EINTR) {
      continue;
    }
    if (received <= 0) {
      return NULL;
    }
    used += (size_t)received;
    request[used] = '\0';
    if (strstr(request, "\r\n\r\n")) {
      const char prefix[] = "GET /hello/";
      if (strncmp(request, prefix, sizeof(prefix) - 1) != 0) {
        return NULL;
      }

      char* name = request + sizeof(prefix) - 1;
      char* end = name + strcspn(name, " ?\r\n/");
      if (end == name || (*end != ' ' && *end != '?')) {
        return NULL;
      }
      *end = '\0';
      return name;
    }
  }
  return NULL;
}

static int format_message(const char* name, char* message) {
  while (*name) {
    unsigned char ch = *name++;
    if (ch == '%') {
      if (!isxdigit((unsigned char)name[0]) ||
          !isxdigit((unsigned char)name[1])) {
        return 0;
      }
      char encoded[] = {name[0], name[1], '\0'};
      ch = (unsigned char)strtol(encoded, NULL, 16);
      name += 2;
    }
    if (ch < 32) {
      return 0;
    }
    if (ch == '"' || ch == '\\') {
      *message++ = '\\';
    }
    *message++ = ch;
  }
  *message = '\0';
  return 1;
}

static void send_response(struct task* task, int client, const char* status,
                          const char* body, http_write write_client) {
  char header[128];
  size_t body_length = strlen(body);
  int header_length = snprintf(header, sizeof(header),
                               "HTTP/1.1 %s\r\n"
                               "Content-Type: application/json\r\n"
                               "Content-Length: %zu\r\n"
                               "Connection: close\r\n\r\n",
                               status, body_length);

  const char* parts[] = {header, body};
  size_t lengths[] = {(size_t)header_length, body_length};
  for (size_t i = 0; i < 2; ++i) {
    size_t sent = 0;
    while (sent < lengths[i]) {
      ssize_t n = write_client(task, client, parts[i] + sent, lengths[i] - sent);
      if (n < 0 && errno == EINTR) {
        continue;
      }
      if (n <= 0) {
        return;
      }
      sent += (size_t)n;
    }
  }
}

void http_handle_client(struct task* task, int client,
                        http_read read_client, http_write write_client) {
  char request[4096];
  char* name = read_name(task, client, request, sizeof(request), read_client);

  char body[2 * sizeof(request) + 32] = "{\"message\":\"";
  if (!name || !format_message(name, body + strlen(body))) {
    send_response(task, client, "404 Not Found", "{}", write_client);
    return;
  }
  strcat(body, "\"}");
  send_response(task, client, "200 OK", body, write_client);
}
