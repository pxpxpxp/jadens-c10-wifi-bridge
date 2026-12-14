#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace c10 {
constexpr uint32_t IdleMs = 15000;
constexpr size_t Block = 4096;
constexpr size_t JobLimit = 16 * 1024 * 1024;
inline bool expired(uint32_t now, uint32_t since, uint32_t limit = IdleMs) {
  return uint32_t(now-since) >= limit;
}
inline bool printerInterface(unsigned cls, unsigned sub, unsigned proto, unsigned alt) {
  return cls==7 && sub==1 && (proto==1 || proto==2) && alt==0;
}
inline bool bulkOut(unsigned address, unsigned attributes) {
  return (address & 0x80)==0 && address!=0 && (attributes & 3)==2;
}
inline bool expectedName(const char *s) {
  if (!s) return false;
  for (; *s; ++s) {
    if ((s[0]=='C' || s[0]=='c') && s[1]=='1' && s[2]=='0' &&
        (s[3]=='\0' || s[3]==' ' || s[3]=='-' || s[3]=='_')) return true;
  }
  return false;
}
inline bool expectedDevice(unsigned vid, unsigned pid, const char *product) {
  // This specific C10 variant uses the generic USB string "Printer".
  const bool observedVariant = vid==0x353d && pid==0x124d &&
                               product && strcmp(product, "Printer")==0;
  return observedVariant || expectedName(product);
}
inline bool jobFits(size_t received, size_t added) {
  return received<=JobLimit && added<=JobLimit-received;
}
}
