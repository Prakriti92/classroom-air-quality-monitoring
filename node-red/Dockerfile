FROM nodered/node-red:4.1
# InfluxDB nodes
RUN npm install --no-audit --no-fund node-red-contrib-influxdb@0.7.0
# Flows are loaded automatically on the first start; the token comes from INFLUX_TOKEN.
COPY --chown=node-red:node-red flows_smart_classroom.json /usr/src/node-red/seed/flows.json
COPY --chown=node-red:node-red start.sh /usr/src/node-red/start.sh
USER root
RUN sed -i 's/\r$//' /usr/src/node-red/start.sh && chmod +x /usr/src/node-red/start.sh
USER node-red
ENTRYPOINT ["/usr/src/node-red/start.sh"]
