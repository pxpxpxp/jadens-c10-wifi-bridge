#!/bin/sh
set -eu
test "$#" = 1
package=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r "$package"/. "$tmp/"
cd "$tmp"
mkdir mock
export PATH="$tmp/mock:$PATH"
export FLASH_LOG="$tmp/log"
cat > mock/python <<'MOCK'
#!/bin/sh
printf '%s\n' "$*" >> "$FLASH_LOG"
case " $* " in
  *" flash-id "*) printf 'Detected flash size: %s\n' "${FAKE_SIZE:-16MB}";;
esac
MOCK
chmod +x mock/python
./flash.sh airprint /dev/mock > /dev/null
./flash.sh rollback /dev/mock > /dev/null
test "$(grep -c write-flash "$FLASH_LOG")" = 2
grep -q '0x0 airprint/bootloader.bin 0x8000 airprint/partitions.bin 0x10000 airprint/firmware.bin' "$FLASH_LOG"
grep -q '0xe000 rollback-0.1.2/boot_app0.bin' "$FLASH_LOG"
! FAKE_SIZE=8MB ./flash.sh airprint /dev/mock > /dev/null 2>&1
test "$(grep -c write-flash "$FLASH_LOG")" = 2
printf 'changed' >> airprint/firmware.bin
! ./flash.sh airprint /dev/mock > /dev/null 2>&1
test "$(grep -c flash-id "$FLASH_LOG")" = 3
test "$(grep -c write-flash "$FLASH_LOG")" = 2
echo "Flash dry run: correct offsets and refusal on eight-megabyte board or bad checksum."
