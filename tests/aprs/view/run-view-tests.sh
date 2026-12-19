#!/bin/sh
set -eu
cd "$(dirname "$0")"
APP=${APP_ROOT:-../../../App}
gcc -std=gnu11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Wall -Wextra -Werror \
 -DENABLE_GOGUFW_APRS_CORE -DENABLE_FEAT_F4HWN -DENABLE_FEAT_F4HWN_OVERLAY_APPS -DENABLE_FEAT_F4HWN_FW_ASSETS -DENABLE_SMALL_BOLD \
 -Itest-stubs -I../stubs -I"$APP" -I"$APP/app/aprs" test_ui_view.c "$APP/app/aprs/aprs_core.c" "$APP/app/text_input.c" "$APP/font.c" -o test_ui_view
ASAN_OPTIONS=detect_leaks=0 ./test_ui_view
