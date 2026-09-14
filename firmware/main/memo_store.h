#pragma once
#include <cstddef>
#include <cstdint>
// Two alternating slots, committed only after payload verification.
struct MemoStorage {
  bool (*read)(size_t, void *, size_t);
  bool (*write)(size_t, const void *, size_t);
  bool (*erase)(size_t, size_t);
};
constexpr size_t MEMO_SLOT_SIZE = 262144;
bool memo_store_save(const MemoStorage &, const int16_t *, uint32_t);
uint32_t memo_store_load(const MemoStorage &, int16_t *, uint32_t);
const MemoStorage &memo_storage();
