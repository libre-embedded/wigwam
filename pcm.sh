#!/bin/bash

set -e

ninja opt

./venv/bin/runtimepy arbiter ./tasks/pcm.yaml
