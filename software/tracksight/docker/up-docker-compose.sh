#!/usr/bin/env bash
source "$(dirname "$0")/compose-env.sh"

echo "Running $CONTAINER_RUNTIME compose with $1"
$CONTAINER_RUNTIME compose -f "$1" up --build "${@:2}"
