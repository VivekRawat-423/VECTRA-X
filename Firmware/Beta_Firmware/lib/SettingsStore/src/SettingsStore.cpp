#include "SettingsStore.h"
#include <EEPROM.h>
#include <string.h>
#include <stddef.h>

namespace {

const uint32_t kMagic   = 0x48583731;   // "HX71"
const uint16_t kVersion = 1;

const uint32_t kPotMagic   = 0x48583750;   // "HX7P"
const uint16_t kPotVersion = 1;
const int      kPotOffset  = 128;          // second block, after the axis block

struct Blob {
  uint32_t        magic;
  uint16_t        version;
  uint8_t         count;
  uint8_t         reserved;
  ForceAxisConfig axes[SettingsStore::kMaxAxes];
  uint32_t        checksum;
};

struct PotBlob {
  uint32_t magic;
  uint16_t version;
  uint8_t  count;
  uint8_t  reserved;
  PotEnds  ends[SettingsStore::kMaxPots];
  uint32_t checksum;
};

static_assert(sizeof(Blob) <= (size_t)kPotOffset, "axis block overlaps the pot block");

bool eepromStarted = false;

void startEeprom() {
  if (!eepromStarted) {
    EEPROM.begin(256);
    eepromStarted = true;
  }
}

// FNV-1a over everything except the checksum field itself
template <typename T>
uint32_t checksumOf(const T &b) {
  const uint8_t *p = reinterpret_cast<const uint8_t *>(&b);
  size_t n = offsetof(T, checksum);
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

}  // namespace

bool SettingsStore::load(ForceAxisConfig *out, uint8_t count) {
  startEeprom();
  Blob b;
  EEPROM.get(0, b);

  if (b.magic != kMagic || b.version != kVersion) return false;
  if (b.count == 0 || b.count > kMaxAxes)           return false;
  if (b.checksum != checksumOf(b))                  return false;

  uint8_t n = (count < b.count) ? count : b.count;
  for (uint8_t i = 0; i < n; i++) out[i] = b.axes[i];
  return true;
}

bool SettingsStore::loadPots(PotEnds *out, uint8_t count) {
  startEeprom();
  PotBlob b;
  EEPROM.get(kPotOffset, b);

  if (b.magic != kPotMagic || b.version != kPotVersion) return false;
  if (b.count == 0 || b.count > kMaxPots)               return false;
  if (b.checksum != checksumOf(b))                      return false;

  uint8_t n = (count < b.count) ? count : b.count;
  for (uint8_t i = 0; i < n; i++) out[i] = b.ends[i];
  return true;
}

bool SettingsStore::save(const ForceAxisConfig *in, uint8_t count, const PotEnds *pots, uint8_t potCount) {
  startEeprom();
  if (count > kMaxAxes) count = kMaxAxes;

  Blob b;
  memset(&b, 0, sizeof(b));           // makes padding bytes deterministic for the checksum
  b.magic   = kMagic;
  b.version = kVersion;
  b.count   = count;
  for (uint8_t i = 0; i < count; i++) b.axes[i] = in[i];
  b.checksum = checksumOf(b);
  EEPROM.put(0, b);

  if (pots && potCount > 0) {
    if (potCount > kMaxPots) potCount = kMaxPots;
    PotBlob p;
    memset(&p, 0, sizeof(p));
    p.magic   = kPotMagic;
    p.version = kPotVersion;
    p.count   = potCount;
    for (uint8_t i = 0; i < potCount; i++) p.ends[i] = pots[i];
    p.checksum = checksumOf(p);
    EEPROM.put(kPotOffset, p);
  }
  return EEPROM.commit();             // one flash write for both blocks
}
