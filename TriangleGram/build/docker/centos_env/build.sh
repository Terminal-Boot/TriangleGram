#!/bin/bash
set -e

cd Telegram
./configure.sh "$@"
cmake --build ../out --config "${CONFIG:-Release}" ${KEEP_GOING:+-- -k 0}
