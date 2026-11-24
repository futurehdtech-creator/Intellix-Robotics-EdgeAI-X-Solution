#!/bin/sh
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "${1:-help}" in
  live) exec "$DIR/run.sh" live ;;
  raw|check|info|probe) exec "$DIR/run.sh" "$1" ;;
  *) echo 'Usage: ./run_dual.sh live|raw|check|info|probe'; echo 'One process owns both cameras and EFM feeders. Mapping is config/face.ini.' ;;
esac
