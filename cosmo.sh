#!/usr/bin/env bash
# Unzip https://cosmo.zip/pub/cosmocc/cosmocc-5.1.0.zip (SHA-256
# 5b315854a1700760dbb9bd4b0278e924b55cbc368d233cce429c7e6d0ea2ca69)
# and put its bin/ on PATH, or set COSMOCC=/path/to/bin/cosmocc.
set -euo pipefail
cd "$(dirname "$0")"
exec ./ape/build.sh --linux
