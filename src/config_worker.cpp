#include "config_runtime.h"

#include <stdio.h>
#include <string.h>

#include <atomic>

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "console_log.h"

#include "chord_store.h"
#include "chord_timing.h"
#include "chord_timing_store.h"
#include "chords.h"
#include "config_timing_json.h"
#include "mem.h"

struct JobBus {
  std::atomic<uint8_t> phase;
  ConfigJobKind kind;
  bool main_ok;
  unsigned count;
  ChordTiming timing;
  char *body;
  size_t body_len;
  int code;
  char *response;
};

static JobBus g_job{};
static TaskHandle_t g_worker = nullptr;

void config_job_load(ConfigJobSlot *out) {
  if (out == nullptr) return;
  out->phase = static_cast<ConfigJobPhase>(g_job.phase.load(std::memory_order_acquire));
  out->kind = g_job.kind;
  out->main_ok = g_job.main_ok;
  out->count = g_job.count;
  out->timing = g_job.timing;
  out->body = g_job.body;
  out->body_len = g_job.body_len;
  out->code = g_job.code;
  out->response = g_job.response;
}

void config_job_publish(const ConfigJobSlot &slot) {
  g_job.kind = slot.kind;
  g_job.main_ok = slot.main_ok;
  g_job.count = slot.count;
  g_job.timing = slot.timing;
  g_job.body = slot.body;
  g_job.body_len = slot.body_len;
  g_job.code = slot.code;
  g_job.response = slot.response;
  g_job.phase.store(static_cast<uint8_t>(slot.phase), std::memory_order_release);
}

static void mark_done(ConfigJobSlot *slot) {
  if (!config_job_finish(slot)) return;
  config_job_publish(*slot);
}

static void mark_need_main(ConfigJobSlot *slot) {
  if (!config_job_need_main(slot)) return;
  config_job_publish(*slot);
}

static void remember_error(ConfigJobSlot *slot, int code, const char *msg) {
  slot->code = code;
  mem_free(slot->response);
  slot->response = config_json_error(msg);
  mark_done(slot);
}

char *config_format_timing_json(bool with_ok) {
  char *buf = static_cast<char *>(mem_alloc(768));
  if (buf == nullptr) return nullptr;
  size_t wrote = 0;
  if (!config_timing_format(chord_timing_current(), chord_timing_factory(), chord_timing_limits(),
                            with_ok, buf, 768, &wrote)) {
    mem_free(buf);
    return nullptr;
  }
  return buf;
}

static void run_timing_post(ConfigJobSlot *slot) {
  char err[120];
  err[0] = '\0';
  ChordTiming timing;
  if (!config_timing_parse(slot->body, slot->body_len, &timing, err, sizeof(err))) {
    mem_free(slot->body);
    slot->body = nullptr;
    remember_error(slot, 400, err[0] != '\0' ? err : "JSON 格式不對");
    return;
  }
  mem_free(slot->body);
  slot->body = nullptr;
  if (!chord_timing_accept(timing, err, sizeof(err))) {
    remember_error(slot, 400, err[0] != '\0' ? err : "時間參數不對");
    return;
  }
  if (!chord_timing_store_save(timing)) {
    remember_error(slot, 500, "存檔失敗");
    return;
  }
  slot->timing = timing;
  mark_need_main(slot);
}

static void run_timing_reset(ConfigJobSlot *slot) {
  if (!chord_timing_store_clear()) {
    remember_error(slot, 500, "存檔失敗");
    return;
  }
  mark_need_main(slot);
}

static void run_queued(ConfigJobSlot *slot) {
  if (slot->kind == ConfigJobKind::Get) {
    char *json = chords_format_json();
    if (json == nullptr) {
      remember_error(slot, 500, "記憶體不足");
      return;
    }
    slot->response = json;
    slot->code = 200;
    mark_done(slot);
    return;
  }

  if (slot->kind == ConfigJobKind::Reset) {
    if (!chords_fs_ready()) {
      remember_error(slot, 500, "檔案系統還沒備好");
      return;
    }
    // Factory load runs on the scan core first. Files stay until that succeeds.
    mark_need_main(slot);
    return;
  }
  remember_error(slot, 500, "失敗");
}

static void run_post(ConfigJobSlot *slot) {
  if (chords_save_blocked()) {
    mem_free(slot->body);
    slot->body = nullptr;
    chords_drop_staged();
    remember_error(slot, 500, "記憶體不足");
    return;
  }
  if (!chords_fs_ready()) {
    mem_free(slot->body);
    slot->body = nullptr;
    remember_error(slot, 500, "檔案系統還沒備好");
    return;
  }
  char err[160];
  err[0] = '\0';
  const ChordStageStatus staged = chords_stage_json(slot->body, slot->body_len, err, sizeof(err));
  if (staged != ChordStageStatus::Ok) {
    chords_drop_staged();
    mem_free(slot->body);
    slot->body = nullptr;
    remember_error(slot, staged == ChordStageStatus::NoMemory ? 500 : 400,
                   err[0] != '\0' ? err : "JSON 格式不對");
    return;
  }
  const bool wrote = chord_store_replace(reinterpret_cast<const uint8_t *>(slot->body),
                                         slot->body_len);
  mem_free(slot->body);
  slot->body = nullptr;
  if (!wrote) {
    chords_drop_staged();
    remember_error(slot, 500, "存檔失敗");
    return;
  }
  mark_need_main(slot);
}

static void run_resume(ConfigJobSlot *slot) {
  if (slot->kind == ConfigJobKind::Post) {
    if (!slot->main_ok) {
      chord_store_restore();
      remember_error(slot, 500, "存檔失敗");
      return;
    }
    chord_store_drop_bak();
    char *buf = static_cast<char *>(mem_alloc(80));
    if (buf == nullptr) {
      remember_error(slot, 500, "記憶體不足");
      return;
    }
    snprintf(buf, 80, "{\"ok\":true,\"source\":\"saved\",\"count\":%u}", slot->count);
    slot->response = buf;
    slot->code = 200;
    mark_done(slot);
    return;
  }
  if (slot->kind == ConfigJobKind::TimingPost || slot->kind == ConfigJobKind::TimingReset) {
    if (!slot->main_ok) {
      remember_error(slot, 500, "失敗");
      return;
    }
    char *json = config_format_timing_json(true);
    if (json == nullptr) {
      remember_error(slot, 500, "記憶體不足");
      return;
    }
    slot->response = json;
    slot->code = 200;
    mark_done(slot);
    return;
  }
  if (!slot->main_ok) {
    remember_error(slot, 500, "記憶體不足");
    return;
  }
  if (slot->kind == ConfigJobKind::Reset && !chord_store_erase()) {
    remember_error(slot, 500, "存檔失敗");
    return;
  }
  char *json = chords_format_json();
  if (json == nullptr) {
    remember_error(slot, 500, "記憶體不足");
    return;
  }
  slot->response = json;
  slot->code = 200;
  mark_done(slot);
}

static void worker_fn(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    ConfigJobSlot slot;
    config_job_load(&slot);
    switch (config_job_worker_action(slot)) {
      case ConfigJobAction::RunPost:
        run_post(&slot);
        break;
      case ConfigJobAction::RunGet:
      case ConfigJobAction::RunReset:
        run_queued(&slot);
        break;
      case ConfigJobAction::RunTimingPost:
        run_timing_post(&slot);
        break;
      case ConfigJobAction::RunTimingReset:
        run_timing_reset(&slot);
        break;
      case ConfigJobAction::RunResume:
        run_resume(&slot);
        break;
      case ConfigJobAction::None:
        break;
    }
  }
}

void config_job_on_scan() {
  ConfigJobSlot slot;
  config_job_load(&slot);
  if (slot.phase != ConfigJobPhase::NeedMain) return;
  bool ok = false;
  if (slot.kind == ConfigJobKind::Post) {
    ok = chords_commit_staged();
    if (!ok) chords_drop_staged();
    else slot.count = static_cast<unsigned>(chords_count());
  } else if (slot.kind == ConfigJobKind::Reset) {
    ok = chords_load_factory();
  } else if (slot.kind == ConfigJobKind::TimingPost) {
    chord_timing_apply(slot.timing);
    ok = true;
  } else if (slot.kind == ConfigJobKind::TimingReset) {
    chord_timing_use_factory();
    ok = true;
  }
  if (!config_job_applied(&slot, ok)) return;
  config_job_publish(slot);
  if (g_worker != nullptr) xTaskNotifyGive(g_worker);
}

ConfigJobQueue config_job_submit(ConfigJobKind kind, char *body, size_t len) {
  ConfigJobSlot slot;
  config_job_load(&slot);
  const ConfigJobQueue result = config_job_queue(&slot, kind, g_worker != nullptr);
  if (result != ConfigJobQueue::Ok) {
    mem_free(body);
    return result;
  }
  slot.body = body;
  slot.body_len = len;
  slot.response = nullptr;
  slot.code = 500;
  slot.count = 0;
  config_job_publish(slot);
  xTaskNotifyGive(g_worker);
  return ConfigJobQueue::Ok;
}

void config_worker_start() {
  if (g_worker != nullptr) return;
  const BaseType_t ok = xTaskCreatePinnedToCore(worker_fn, "cfghttp", 16384, nullptr, 1, &g_worker,
                                                0);
  if (ok != pdPASS) {
    g_worker = nullptr;
    console_println("HTTP worker failed; chord save and load stay off");
  }
}
