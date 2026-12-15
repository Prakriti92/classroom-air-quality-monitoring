#!/bin/sh
# Runs before Node-RED.
# 1) writes the InfluxDB token from the environment into the credentials file,
# 2) loads the project flows once per data volume (the image ships a default empty flow,
#    so we cannot rely on flows.json being absent; a marker file records that we seeded).
set -e
if [ -n "$INFLUX_TOKEN" ]; then
  printf '{"62dda32b16fa539b":{"token":"%s"}}' "$INFLUX_TOKEN" > /data/flows_cred.json
fi
if [ ! -f /data/.flows_seeded ]; then
  cp /usr/src/node-red/seed/flows.json /data/flows.json
  touch /data/.flows_seeded
fi
exec /usr/src/node-red/entrypoint.sh "$@"
