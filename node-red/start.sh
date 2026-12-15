#!/bin/sh
# Runs before Node-RED. 1) writes the InfluxDB token from the environment into the
# credentials file, 2) seeds the flows on the first start (empty /data volume).
set -e
if [ -n "$INFLUX_TOKEN" ]; then
  printf '{"62dda32b16fa539b":{"token":"%s"}}' "$INFLUX_TOKEN" > /data/flows_cred.json
fi
if [ ! -f /data/flows.json ]; then
  cp /usr/src/node-red/seed/flows.json /data/flows.json
fi
exec /usr/src/node-red/entrypoint.sh "$@"
