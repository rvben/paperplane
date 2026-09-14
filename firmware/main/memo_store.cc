#include "memo_store.h"
#include <algorithm>
#include <cstring>
namespace {
struct Header {
  uint32_t magic, version, sequence, samples, crc, reserved[3];
};
constexpr uint32_t MAGIC = 0x50504d31;
uint32_t crc_update(uint32_t crc, const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    crc ^= p[i];
    for (int b = 0; b < 8; b++)
      crc = (crc >> 1) ^ (0xedb88320u & uint32_t(-int(crc & 1)));
  }
  return crc;
}
bool valid(const MemoStorage &s, int slot, Header &h) {
  size_t base = slot * MEMO_SLOT_SIZE;
  if (!s.read(base, &h, sizeof(h)) || h.magic != MAGIC || h.version != 1 ||
      h.samples == 0 || h.samples > 128000)
    return false;
  uint8_t buf[1024];
  uint32_t crc = ~0u;
  for (size_t at = 0; at < h.samples * 2; at += sizeof(buf)) {
    size_t n = std::min(sizeof(buf), size_t(h.samples * 2) - at);
    if (!s.read(base + sizeof(h) + at, buf, n))
      return false;
    crc = crc_update(crc, buf, n);
  }
  return ~crc == h.crc;
}
int latest(const MemoStorage &s, Header &out) {
  Header a = {}, b = {};
  bool va = valid(s, 0, a), vb = valid(s, 1, b);
  if (!va && !vb)
    return -1;
  int slot = vb && (!va || int32_t(b.sequence - a.sequence) > 0) ? 1 : 0;
  out = slot ? b : a;
  return slot;
}
} // namespace
bool memo_store_save(const MemoStorage &s, const int16_t *p, uint32_t n) {
  if (!p || n == 0 || n > 128000)
    return false;
  Header old = {};
  int current = latest(s, old);
  int slot = current == 0 ? 1 : 0;
  size_t base = slot * MEMO_SLOT_SIZE;
  Header h = {MAGIC,
              1,
              old.sequence + 1,
              n,
              ~crc_update(~0u, (const uint8_t *)p, n * 2),
              {0, 0, 0}};
  if (!s.erase(base, MEMO_SLOT_SIZE) || !s.write(base + sizeof(h), p, n * 2))
    return false;
  // Verify data before committing its header; interruption leaves old slot
  // valid.
  uint8_t buf[1024];
  uint32_t crc = ~0u;
  for (size_t at = 0; at < n * 2; at += sizeof(buf)) {
    size_t count = std::min(sizeof(buf), size_t(n * 2) - at);
    if (!s.read(base + sizeof(h) + at, buf, count))
      return false;
    crc = crc_update(crc, buf, count);
  }
  if (~crc != h.crc || !s.write(base, &h, sizeof(h)))
    return false;
  Header check = {};
  return valid(s, slot, check);
}
uint32_t memo_store_load(const MemoStorage &s, int16_t *p, uint32_t cap) {
  Header h = {};
  int slot = latest(s, h);
  if (slot < 0 || h.samples > cap || !p)
    return 0;
  return s.read(slot * MEMO_SLOT_SIZE + sizeof(h), p, h.samples * 2) ? h.samples
                                                                     : 0;
}
