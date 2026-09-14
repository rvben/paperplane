#include "memo_store.h"
#include <cstdio>
#include <cstdlib>
#include <string>
static std::string path() {
  const char *p = getenv("ESPRITE_STATE_DIR");
  return std::string(p ? p : "/tmp/esprite") + "/memo-slots.bin";
}
static bool read_data(size_t at, void *p, size_t n) {
  FILE *f = fopen(path().c_str(), "rb");
  if (!f)
    return false;
  bool ok = fseek(f, at, SEEK_SET) == 0 && fread(p, 1, n, f) == n;
  fclose(f);
  return ok;
}
static bool write_data(size_t at, const void *p, size_t n) {
  FILE *f = fopen(path().c_str(), "r+b");
  if (!f)
    f = fopen(path().c_str(), "w+b");
  if (!f)
    return false;
  bool ok = fseek(f, at, SEEK_SET) == 0 && fwrite(p, 1, n, f) == n;
  ok = fclose(f) == 0 && ok;
  return ok;
}
static bool erase_data(size_t at, size_t n) {
  unsigned char b[1024];
  for (auto &v : b)
    v = 255;
  for (size_t i = 0; i < n; i += sizeof(b))
    if (!write_data(at + i, b, sizeof(b)))
      return false;
  return true;
}
const MemoStorage &memo_storage() {
  static MemoStorage s = {read_data, write_data, erase_data};
  return s;
}
