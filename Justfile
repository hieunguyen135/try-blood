blood := env('BLOOD', 'blood')

build:
    BLOOD_CPU=generic "{{blood}}" build --release --opt z --lto full -o try
    chmod 755 try

check:
    "{{blood}}" check
    "{{blood}}" lint
    "{{blood}}" test --release

verify: check build
    bash tests/integration.sh ./try
    uv run --no-project tests/terminal.py ./try

cosmo:
    BLOOD_CPU=generic ./cosmo.sh
    bash tests/integration.sh ./try-cosmo
    uv run --no-project tests/terminal.py ./try-cosmo

# --seeds selects only parameterized tests. Run the complete suite separately.
stress:
    #!/usr/bin/env bash
    set -eu
    export BLOOD_NO_VERDICT_CACHE=1
    "{{blood}}" test
    "{{blood}}" test --release --seeds 4096
    for mode in --asan --ubsan --guard --guard=underflow; do
        "{{blood}}" test "$mode"
        "{{blood}}" test "$mode" --seeds 128
    done

ape:
    ./ape/build.sh
    bash tests/integration.sh ./try.com
    uv run --no-project tests/terminal.py ./try.com

arm:
    bash tests/arm.sh

verify-all: verify stress cosmo ape arm
