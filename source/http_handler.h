#pragma once

#include <sys/types.h>

struct task;

typedef ssize_t (*http_read)(struct task*, int, void*, size_t);
typedef ssize_t (*http_write)(struct task*, int, const void*, size_t);

void http_handle_client(struct task* task, int client,
                        http_read read_client, http_write write_client);
