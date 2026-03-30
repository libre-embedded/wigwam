#!/bin/bash

set -e

ninja opt

chrt -f 30 ./venv/bin/runtimepy arbiter ./tasks/pcm.yaml
