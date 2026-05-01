const express = require('express');
const http = require('http');
const mqtt = require('mqtt');
const { Server } = require('socket.io');

const app = express();
const server = http.createServer(app);
const io = new Server(server);

// MQTT broker
const broker = 'mqtt://broker.hivemq.com';
const topic = 'esp32/SlotsCarParkingDisponible2388378738738738738';

const client = mqtt.connect(broker);

// serve frontend
app.use(express.static(__dirname));

// MQTT connection
client.on('connect', () => {
  console.log('Connected to MQTT broker');
  client.subscribe(topic);
});

// receive MQTT data from ESP32
client.on('message', (topic, message) => {
  const data = message.toString();
  console.log('MQTT:', data);

  // send to browser in real-time
  io.emit('parking-update', data);
});

// socket connection (browser)
io.on('connection', (socket) => {
  console.log('Client connected');
});

server.listen(3000, () => {
  console.log('Dashboard running on http://localhost:3000');
});