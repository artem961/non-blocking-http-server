#include "blocking_handler.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "coroed/api/task.h"

static void send_response(int client, const char* status, const char* body) {
  char header[160];
  int length = snprintf(header, sizeof(header),
                        "HTTP/1.1 %s\r\n"
                        "Content-Type: application/json\r\n"
                        "Content-Length: %zu\r\n"
                        "Connection: close\r\n\r\n",
                        status, strlen(body));

  const char* parts[] = {header, body};
  size_t sizes[] = {(size_t)length, strlen(body)};
  for (size_t i = 0; i < 2; ++i) {
    const char* data = parts[i];
    size_t remaining = sizes[i];
    while (remaining > 0) {
      ssize_t sent = send(client, data, remaining, MSG_NOSIGNAL);
      if (sent < 0 && errno == EINTR) {
        continue;
      }
      if (sent <= 0) {
        return;
      }
      data += sent;
      remaining -= (size_t)sent;
    }
  }
}

static int hex_digit(unsigned char ch) {
  if (ch >= '0' && ch <= '9') {
    return ch - '0';
  }
  if (ch >= 'a' && ch <= 'f') {
    return ch - 'a' + 10;
  }
  if (ch >= 'A' && ch <= 'F') {
    return ch - 'A' + 10;
  }
  return -1;
}

static int escape_name(const char* name, char* output) {
  while (*name != '\0') {
    unsigned char ch = *name++;
    if (ch == '%') {
      if (name[0] == '\0' || name[1] == '\0') {
        return -1;
      }
      int high = hex_digit(name[0]);
      int low = hex_digit(name[1]);
      if (high < 0 || low < 0) {
        return -1;
      }
      ch = (unsigned char)(high * 16 + low);
      name += 2;
    }
    if (ch < 32) {
      output += sprintf(output, "\\u%04x", (unsigned int)ch);
    } else {
      if (ch == '"' || ch == '\\') {
        *output++ = '\\';
      }
      *output++ = ch;
    }
  }
  *output = '\0';
  return 0;
}

static void handle_client(int client) {
  char request[4096] = {0};
  size_t used = 0;
  while (strstr(request, "\r\n\r\n") == NULL) {
    if (used == sizeof(request) - 1) {
      send_response(client, "431 Request Header Fields Too Large", "{}");
      return;
    }
    ssize_t received = recv(client, request + used, sizeof(request) - 1 - used, 0);
    if (received < 0 && errno == EINTR) {
      continue;
    }
    if (received <= 0) {
      return;
    }
    used += (size_t)received;
    request[used] = '\0';
  }

  char* line_end = strstr(request, "\r\n");
  *line_end = '\0';
  char* path = strchr(request, ' ');
  char* version = path ? strchr(path + 1, ' ') : NULL;
  if (!version || strncmp(version + 1, "HTTP/1.", 7) != 0) {
    send_response(client, "400 Bad Request", "{}");
    return;
  }
  *path++ = '\0';
  *version = '\0';
  if (strcmp(request, "GET") != 0) {
    send_response(client, "405 Method Not Allowed", "{}");
    return;
  }

  char* query = strchr(path, '?');
  if (query) {
    *query = '\0';
  }
  const char prefix[] = "/hello/";
  if (strncmp(path, prefix, sizeof(prefix) - 1) != 0 ||
      path[sizeof(prefix) - 1] == '\0' ||
      strchr(path + sizeof(prefix) - 1, '/')) {
    send_response(client, "404 Not Found", "{}");
    return;
  }

  char body[6 * sizeof(request) + 32] = "{\"message\":\"";
  char* message = body + strlen(body);
  if (escape_name(path + sizeof(prefix) - 1, message) < 0) {
    send_response(client, "400 Bad Request", "{}");
    return;
  }
  strcat(message, "\"}");
  send_response(client, "200 OK", body);
}

TASK_DEFINE(blocking_client_task, void, argument) {
  (void)__self;
  int client = (int)(intptr_t)argument;
  handle_client(client);
  close(client);
}
