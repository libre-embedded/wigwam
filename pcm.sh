#!/bin/bash

ninja opt

./venv/bin/runtimepy arbiter ./tasks/pcm.yaml
