#!/usr/bin/env bash
source "$(dirname "$0")/compose-env.sh"

echo "Downing $CONTAINER_RUNTIME compose with $1"
$CONTAINER_RUNTIME compose -f "$1" down "${@:2}"
