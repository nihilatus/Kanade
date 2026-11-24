#pragma once

#include <stddef.h>
#include <stdint.h>

#include "chord_timing.h"

// One chord-table job, shared by the key-scan poll and the HTTP worker.
// The phase is the only synchronization word. kind and main_ok are written
// before a release store of the phase, and read only after an acquire load
// of the phase that grants ownership:
//   Idle      — poll may queue
//   Queued    — worker may parse, read, or write the file
//   NeedMain  — poll may commit the live table or apply timing on the scan core
//   Resume    — worker may roll the file back or build the response
//   Done      — poll may take the response and return to Idle
// A missing worker never queues. Heavy work does not fall back onto the scan.

enum class ConfigJobPhase : uint8_t { Idle = 0, Queued = 1, NeedMain = 2, Resume = 3, Done = 4 };

// Post, Reset, TimingPost, and TimingReset enter NeedMain so live state only
// changes on the scan core.
enum class ConfigJobKind : uint8_t {
  None = 0,
  Get = 1,
  Post = 2,
  Reset = 3,
  TimingPost = 4,
  TimingReset = 5
};

enum class ConfigJobQueue : uint8_t { Ok = 0, Busy, NoWorker };

enum class ConfigJobAction : uint8_t {
  None = 0,
  RunGet,
  RunPost,
  RunReset,
  RunTimingPost,
  RunTimingReset,
  RunResume
};

// The only record that crosses the scan core and the HTTP worker. Publish
// writes every field, then release-stores phase. A reader acquire-loads phase
// before looking at the rest. body and response are owned by whichever side
// the phase names.
struct ConfigJobSlot {
  ConfigJobPhase phase;
  ConfigJobKind kind;
  bool main_ok;
  unsigned count;
  ChordTiming timing;
  char *body;
  size_t body_len;
  int code;
  char *response;
};

// On Ok, *job is Queued for kind and main_ok is false.
// Busy and NoWorker leave *job unchanged. NoWorker is Idle with no task to run it.
ConfigJobQueue config_job_queue(ConfigJobSlot *job, ConfigJobKind kind, bool worker_up);

// Queued and Resume belong to the worker. Every other phase is None.
ConfigJobAction config_job_worker_action(ConfigJobSlot job);

// Queued (GET, or a POST/reset that failed before the live table) or Resume → Done.
bool config_job_finish(ConfigJobSlot *job);

// Queued POST, reset, timing POST, or timing reset, after storage work, → NeedMain.
bool config_job_need_main(ConfigJobSlot *job);

// NeedMain → Resume. ok is the live-table commit or factory load.
bool config_job_applied(ConfigJobSlot *job, bool ok);

// Done → Idle. The poll has taken the response.
bool config_job_release(ConfigJobSlot *job);
