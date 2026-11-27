#pragma once

// Shared by the connection, the worker, and the scan poll.
// Sockets stay in config_conn.cpp. The job slot is the only cross-core record.

#include <stddef.h>
#include <stdint.h>

#include "config_http.h"
#include "config_job.h"

char *config_json_error(const char *msg);

bool config_token_ok(const HttpRequest &req);
void config_conn_listen();
void config_conn_halt();
void config_conn_abandon_wait();
void config_conn_service();
// Done → send or drop. Does not commit the live table.
void config_conn_take_done();

char *config_format_timing_json(bool with_ok);
void config_worker_start();

// Publishes every field, then release-stores phase. Load acquire-loads phase first.
void config_job_load(ConfigJobSlot *out);
void config_job_publish(const ConfigJobSlot &slot);

// Queues on the worker. Frees body when the queue does not accept it.
// Does not touch the socket.
ConfigJobQueue config_job_submit(ConfigJobKind kind, char *body, size_t len);

// NeedMain only: commit the staged table or apply timing, then Resume.
void config_job_on_scan();
