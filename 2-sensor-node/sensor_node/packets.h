// packets.h — ส่ง packet ผ่าน espnow_link (ห้ามประกาศ struct เอง ใช้จาก protocol.h เท่านั้น)
#pragma once
#include "protocol.h"
#include "espnow_link.h"
#include "config.h"

// ส่ง packet แล้วรอ ACK สูงสุด tries รอบ (รอบละ ACK_TIMEOUT) — คืน true ถ้าได้ ACK, cmd อ่านจาก linkLastCmd()
// same_seq = true ใช้ seq เดิม (ส่ง FALL_CONFIRMED/SOS ซ้ำ ให้กล่องรู้ว่าเป็นเหตุการณ์เดิม)
template <typename P>
bool send_packet(MsgType type, P &p, uint8_t tries, bool same_seq = false) {
  p.hdr.node_id = NODE_ID;
  return linkSend(type, &p, sizeof(p), tries, same_seq);
}

// แปลง sample จาก IMU (float: g, °/s) เป็นรูปแบบใน packet (int16: mg, 0.1 °/s)
// clamp ไว้ในช่วงของ schema NETPIE ไม่งั้นค่าที่เกินจะโดนทิ้ง
inline int16_t imu_to_i16(float v, float scale, float max_abs) {
  if (v > max_abs) v = max_abs;
  if (v < -max_abs) v = -max_abs;
  const float x = v * scale;
  return (int16_t)(x >= 0 ? x + 0.5f : x - 0.5f);
}

// s = [accX, accY, accZ, gyrX, gyrY, gyrZ] (รูปแบบเดียวกับ imu_copy_window)
inline ImuSample to_imu_sample(const float *s) {
  ImuSample out;
  out.acc_x  = imu_to_i16(s[0], IMU_ACC_PER_G, IMU_ACC_MAX_G);
  out.acc_y  = imu_to_i16(s[1], IMU_ACC_PER_G, IMU_ACC_MAX_G);
  out.acc_z  = imu_to_i16(s[2], IMU_ACC_PER_G, IMU_ACC_MAX_G);
  out.gyro_x = imu_to_i16(s[3], IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS);
  out.gyro_y = imu_to_i16(s[4], IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS);
  out.gyro_z = imu_to_i16(s[5], IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS);
  return out;
}
