#!/bin/sh
set -eu
cd "$(dirname "$0")"
c=../upstream/components
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$c/airprint/include" -I"$c/airprint" test_urf.c "$c/airprint/raster.c" "$c/printers/jadens_c10.c" -o test-urf
cc -std=c11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Wno-unused-parameter -I"$c/airprint/include" -I"$c/airprint" test_ipp.c "$c/airprint/airprint.c" "$c/airprint/ipp.c" "$c/airprint/raster.c" "$c/airprint/events.c" "$c/airprint/printer_driver.c" "$c/printers/jadens_c10.c" -pthread -o test-ipp
python3 verify.py
python3 test-ipp.py
