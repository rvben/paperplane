#include "esp_partition.h"
#include "memo_store.h"
static const esp_partition_t *partition() {
  static auto p = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
  return p && p->size >= 2 * MEMO_SLOT_SIZE ? p : nullptr;
}
static bool read_data(size_t at, void *p, size_t n) {
  auto part = partition();
  return part && esp_partition_read(part, at, p, n) == ESP_OK;
}
static bool write_data(size_t at, const void *p, size_t n) {
  auto part = partition();
  return part && esp_partition_write(part, at, p, n) == ESP_OK;
}
static bool erase_data(size_t at, size_t n) {
  auto part = partition();
  return part && esp_partition_erase_range(part, at, n) == ESP_OK;
}
const MemoStorage &memo_storage() {
  static MemoStorage s = {read_data, write_data, erase_data};
  return s;
}
