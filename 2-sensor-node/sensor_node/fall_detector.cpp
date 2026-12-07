#include "fall_detector.h"
#include "config.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <chawissdev-project-1_inferencing.h>

// ถ้าเทรนโมเดลใหม่แล้วรูปแบบ input ไม่ตรงกับ ring buffer จะ compile ไม่ผ่านตรงนี้
static_assert(EI_CLASSIFIER_RAW_SAMPLE_COUNT == IMU_WINDOW_SAMPLES,
              "โมเดลต้องการจำนวน sample ไม่ตรงกับ IMU_WINDOW_SAMPLES");
static_assert(EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME == IMU_AXES,
              "โมเดลต้องการจำนวนแกนไม่ตรงกับ IMU_AXES");
static_assert(EI_CLASSIFIER_FREQUENCY == IMU_SAMPLE_HZ,
              "โมเดลเทรนที่ความถี่ไม่ตรงกับ IMU_SAMPLE_HZ");
static_assert(FALL_VOTE_NEEDED <= FALL_VOTE_WINDOW, "FALL_VOTE_NEEDED ต้องไม่เกิน FALL_VOTE_WINDOW");

namespace {

struct VoteSlot {
  bool  voted;
  float p_fall;
  float peak_sample[IMU_AXES];
};

int      fall_ix = -1;                 // index ของ label "fall" (หาจากชื่อ ไม่ fix ตัวเลข)
VoteSlot votes[FALL_VOTE_WINDOW];      // ผลโหวตล่าสุดแบบวน พร้อม p(fall) และ peak sample ของแต่ละ window
uint8_t  vote_pos = 0;
bool     pending = false;              // โหวตครบแล้ว รอเช็คว่าแขนนิ่ง (ถ้าเปิดใช้)
uint32_t pending_since = 0;
float    best_p_fall = 0;              // ค่าที่ล็อกไว้ตอนโหวตครบ (กันหายระหว่างรอ stillness)
float    best_peak_sample[IMU_AXES];

void clear_votes() {
  memset(votes, 0, sizeof(votes));
  vote_pos = 0;
  best_p_fall = 0;
  memset(best_peak_sample, 0, sizeof(best_peak_sample));
}

int count_votes() {
  int n = 0;
  for (int i = 0; i < FALL_VOTE_WINDOW; i++) n += votes[i].voted ? 1 : 0;
  return n;
}

// หา sample ที่ |a| สูงสุดใน window (g) พร้อมคัดลอก 6 แกนของ sample นั้น
float window_peak(const float *w, float *out_sample) {
  uint16_t best_i = 0;
  float best = -1.0f;
  for (uint16_t i = 0; i < IMU_WINDOW_SAMPLES; i++) {
    const float *s = w + i * IMU_AXES;
    const float m2 = s[0] * s[0] + s[1] * s[1] + s[2] * s[2];
    if (m2 > best) {
      best = m2;
      best_i = i;
    }
  }
  if (out_sample) memcpy(out_sample, w + best_i * IMU_AXES, sizeof(float) * IMU_AXES);
  return best > 0 ? sqrtf(best) : 0;
}

#if FALL_REQUIRE_STILLNESS
// ส่วนเบี่ยงเบนมาตรฐานของ |a| ใน 1 วินาทีล่าสุดของ window (หน่วย g)
// แขนนิ่ง (นอนอยู่หลังล้ม) ~0.0x g, ปรบมือ/เดิน สูงกว่านี้มาก
float recent_acc_std(const float *w) {
  const int n = IMU_SAMPLE_HZ;
  float sum = 0, sq = 0;
  for (int i = IMU_WINDOW_SAMPLES - n; i < IMU_WINDOW_SAMPLES; i++) {
    const float *s = w + i * IMU_AXES;
    const float m = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    sum += m;
    sq += m * m;
  }
  const float mean = sum / n;
  const float var = sq / n - mean * mean;
  return var > 0 ? sqrtf(var) : 0;
}
#endif

}  // namespace

bool fall_detector_begin(float *scratch) {
  fall_detector_reset();
  if (!scratch) return false;
  memset(scratch, 0, sizeof(float) * IMU_WINDOW_SAMPLES * IMU_AXES);

  signal_t signal;
  if (numpy::signal_from_buffer(scratch, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal) != 0) return false;

  ei_impulse_result_t res = {};
  if (run_classifier(&signal, &res, false) != EI_IMPULSE_OK) return false;

  fall_ix = -1;
  for (int i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (strcmp(res.classification[i].label, "fall") == 0) fall_ix = i;
  }
  return fall_ix >= 0;
}

void fall_detector_reset() {
  clear_votes();
  pending = false;
}

FallResult fall_detector_run(float *window) {
  FallResult r = {};

  signal_t signal;
  if (numpy::signal_from_buffer(window, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal) != 0) return r;

  ei_impulse_result_t res = {};
  if (run_classifier(&signal, &res, false) != EI_IMPULSE_OK) return r;

  if (fall_ix < 0) {
    for (int i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
      if (strcmp(res.classification[i].label, "fall") == 0) fall_ix = i;
    }
    if (fall_ix < 0) return r;  // โมเดลไม่มี label "fall"
  }

  float peak_s[IMU_AXES];
  r.ok = true;
  r.p_fall = res.classification[fall_ix].value;
  r.dsp_ms = res.timing.dsp;
  r.nn_ms = res.timing.classification;
  r.peak_g = window_peak(window, peak_s);
  r.vote = r.p_fall >= FALL_PROB_THRESHOLD && r.peak_g >= FALL_IMPACT_MIN_G;

  // 1) เก็บผลโหวตของ window นี้
  votes[vote_pos].voted = r.vote;
  votes[vote_pos].p_fall = r.vote ? r.p_fall : 0;
  if (r.vote) memcpy(votes[vote_pos].peak_sample, peak_s, sizeof(peak_s));
  vote_pos = (vote_pos + 1) % FALL_VOTE_WINDOW;

  // 2) โหวตล้มครบ 2 ใน 3 -> ล็อก conf / IMU peak ที่ p(fall) สูงสุดในกลุ่มที่โหวต แล้วเข้าสถานะรอยืนยัน
  const uint32_t now = millis();
  if (!pending && count_votes() >= FALL_VOTE_NEEDED) {
    best_p_fall = -1.0f;
    for (int i = 0; i < FALL_VOTE_WINDOW; i++) {
      if (votes[i].voted && votes[i].p_fall > best_p_fall) {
        best_p_fall = votes[i].p_fall;
        memcpy(best_peak_sample, votes[i].peak_sample, sizeof(best_peak_sample));
      }
    }
    pending = true;
    pending_since = now;
  }

  // 3) ยืนยัน
  if (pending) {
#if FALL_REQUIRE_STILLNESS
    // รออย่างน้อย 1 วิให้ช่วง 1 วิล่าสุดของ window เป็นช่วงหลังกระแทก แล้วดูว่าแขนนิ่งไหม
    if (now - pending_since >= 1000 && recent_acc_std(window) < FALL_STILL_STD_G) {
      r.detected = true;
    } else if (now - pending_since > FALL_STILL_TIMEOUT_MS) {
      fall_detector_reset();  // ไม่นิ่งภายในเวลา = ไม่ใช่การล้ม
    }
#else
    r.detected = true;
#endif
    if (r.detected) {
      r.best_p_fall = best_p_fall;
      memcpy(r.peak_sample, best_peak_sample, sizeof(best_peak_sample));
      fall_detector_reset();  // ไม่ให้เหตุการณ์เดียวยืนยันซ้ำ
    }
  }

  return r;
}
