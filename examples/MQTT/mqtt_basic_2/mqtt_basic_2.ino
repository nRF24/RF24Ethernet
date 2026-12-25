/*
 *************************************************************************
   RF24Ethernet Arduino library by TMRh20 - 2014-2020

   Automated (mesh) wireless networking and TCP/IP communication stack for RF24 radio modules

   RF24 -> RF24Network -> UIP(TCP/IP) -> RF24Ethernet
                       -> RF24Mesh

        Documentation: http://nRF24.github.io/RF24Ethernet/

 *************************************************************************
 *
 **** EXAMPLE REQUIRES: Arduino MQTT library: https://github.com/256dpi/arduino-mqtt/ ***
 * Shown in Arduino Library Manager as 'MQTT' by Joel Gaehwiler
 *
 *************************************************************************
  Basic MQTT example

 This sketch demonstrates the basic capabilities of the library.
 It connects to an MQTT server then:
  - publishes "hello world" to the topic "outTopic"
  - subscribes to the topic "inTopic", printing out any messages
    it receives.
  - it assumes the received payloads are strings not binary
  - Continually publishes its nodeID to the outTopic

 It will reconnect to the server if the connection is lost using a blocking
 reconnect function.

*/

#include <SPI.h>
#include <RF24.h>
#include <RF24Network.h>
#include <RF24Mesh.h>
#include <RF24Ethernet.h>
#include <MQTT.h>

#define entropyPin A0  // Most supported boards do not require this ie: ESP32, nRF52, etc. as they will use a hardware RNG.

RF24 radio(7, 8);
RF24Network network(radio);
RF24Mesh mesh(radio, network);
RF24EthernetClass RF24Ethernet(radio, network, mesh);

IPAddress ip(10, 10, 2, 4);
IPAddress gateway(10, 10, 2, 2);  //Specify the gateway in case different from the server
IPAddress server(10, 10, 2, 2);   //The ip of the MQTT server
char clientID[20];

void messageReceived(String& topic, String& payload) {
  //Serial.println("incoming: " + topic + " - " + payload);
  Serial.println("incoming: ");
  Serial.print(topic);
  Serial.print(" - ");
  Serial.println(payload);
}

EthernetClient ethClient;
MQTTClient client;

void connect() {
  Serial.print("connecting...");
  const uint32_t clTimeoutStart = millis();
  while (!client.connect(clientID)) {
    Serial.print(".");
    if (millis() - clTimeoutStart > 5001) {
      mesh.renewAddress();
      Serial.println();
      return;
    }
    const uint32_t timerStart = millis();
    //Instead of delay, keep the RF24 stack updating
    while (millis() - timerStart < 1000) {
      Ethernet.update();
    }
  }

  Serial.println("\nconnected!");
  client.publish("outTopic", "hello world");
  client.subscribe("inTopic", 2);
}

void setup() {
  Serial.begin(115200);
#if USE_LWIP == 1
  // When using lwIP, this seed randomizes port and sequence numbers. Use a true RNG if possible
  srand(analogRead(entropyPin));
#endif

  Ethernet.begin(ip, gateway);

  if (mesh.begin()) {
    Serial.println(" OK");
  } else {
    Serial.println(" Failed");
  }

  //Convert the last octet of the IP address to an identifier used
  snprintf(clientID, sizeof(clientID), "arduinoClient%u", (uint8_t)ip[3]);
  Serial.println(clientID);

  client.begin(server, ethClient);
  client.onMessage(messageReceived);
}

uint32_t mesh_timer = 0;
uint32_t pub_timer = 0;

void loop() {
  Ethernet.update();

  if (millis() - mesh_timer > 30000) {  //Every 30 seconds, test mesh connectivity
    mesh_timer = millis();
    mesh.ensureConnection();
    Serial.println();
  }
  if (!client.connected()) {
    connect();
  }

  client.loop();

  // Every second, report to the MQTT server the Node ID of this node
  if (client.connected() && millis() - pub_timer > 3000) {
    pub_timer = millis();
    char msg[32];
    snprintf(msg, sizeof(msg), "Node %u\r\n", (uint8_t)ip[3]);
    client.publish("outTopic", msg);
  }
}
