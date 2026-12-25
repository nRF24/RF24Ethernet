/*
 * TMRh20 2026
 *
 * RF24Ethernet HTTPS (SSL/TLS) ASCII art client using DNS example
 *
 **** EXAMPLE REQUIRES: ***
 *  - An ESP32
 *  - SSLClient (mbedTLS wrapper for any Arduino Client, ESP32):
 *    https://github.com/govorox/SSLClient
 *    NOTE: remove the OPEnSLab 'SSLClient' library first,
 *    both use the same name/header.
 *
 * This is the HTTPS version of Getting_Started_SimpleClient_Mesh_DNS. The TCP
 * connection provided by RF24Ethernet is wrapped in a TLS layer (mbedTLS):
 *
 *     SSLClient (TLS) -> EthernetClient (RF24Ethernet/uIP)
 *
 * This example looks up ascii.co.uk using DNS, connects to it on port 443,
 * verifies its certificate and downloads https://ascii.co.uk/art/101dam
 * The HTML is filtered as it arrives so only the ASCII art (the text inside
 * the page's <pre> blocks) is printed. Define PRINT_RAW_HTML to see everything.
 * The page is around 70KB, so it takes a while to come through over RF24.
 *
 * NOTE: The TLS handshake transfers several KB (certificate chain) and is
 * CPU heavy, so over the RF24 link it can take a number of seconds.
 */

#include <SPI.h>
#include <RF24.h>
#include <RF24Network.h>
#include <RF24Mesh.h>
#include <RF24Ethernet.h>
#include <SSLClient.h>
#include "bootloader_random.h"

/*** Configure the radio CE & CS pins ***/
#define entropyPin A0  // Most supported boards do not require this ie: ESP32, nRF52, etc. as they will use a hardware RNG.

RF24 radio(17, 5);
RF24Network network(radio);
RF24Mesh mesh(radio, network);
RF24EthernetClass RF24Ethernet(radio, network, mesh);

EthernetClient ethClient;
// TLS layer on top of the RF24Ethernet TCP client
SSLClient client(&ethClient);

// Set the IP address we'll be using. The last octet mast match the nodeID (4)
IPAddress myIP(10, 10, 2, 4);
IPAddress myDNS(8, 8, 8, 8);  //Use Google DNS in this example
// If you'll be making outgoing connections from the Arduino to the rest of
// the world, you'll need a gateway set up.
IPAddress gwIP(10, 10, 2, 2);

// Uncomment to skip server certificate verification (encryption only, NO authentication).
// Useful for a first test or for other hosts, not recommended otherwise.
//#define TLS_INSECURE

// The host we will be connecting to
// Note: The gateway will need to be able to forward traffic for internet hosts, see the documentation
const char host[] = "ascii.co.uk";
const char path[] = "/art/aliens";
const uint16_t port = 443;

// Uncomment to print the whole response (headers + HTML) instead of only the ASCII art
//#define PRINT_RAW_HTML

// Root CAs that the host's certificate chains up to: ISRG Root X1 and X2 (Let's Encrypt)
// To connect to a different host, find its root CA with:
//   openssl s_client -connect <host>:443 -servername <host> -showcerts
// The last 'i:' line names the root. Paste that root certificate (PEM) here.
// Several certificates can be pasted one after the other.
// Lines outside the BEGIN/END markers are ignored.
const char ca_cert[] PROGMEM = R"EOF(
# ISRG Root X1
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
# ISRG Root X2
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)EOF";

/**** ASCII art filter ****/
// Prints only what is between <pre> and </pre> in the HTML, one character at a time,
// so the page never needs to be stored in memory.
const char preOpen[] = "<pre>";
const char preClose[] = "</pre>";
bool inPre = false;
uint8_t tagPos = 0;  // How many characters of the tag we are looking for have matched

void resetFilter() {
  inPre = false;
  tagPos = 0;
}

void filterChar(char c) {
#if defined PRINT_RAW_HTML
  Serial.print(c);
#else
  const char* tag = inPre ? preClose : preOpen;

  if (c == tag[tagPos]) {
    tagPos++;
    if (tag[tagPos] == '\0') {  // Whole tag matched
      inPre = !inPre;
      tagPos = 0;
      if (!inPre) {
        Serial.println();
        Serial.println(F("----------------------------------------"));
      }
    }
    return;
  }

  // Not a tag after all: print any characters held back while matching
  if (inPre && tagPos > 0) {
    Serial.write(tag, tagPos);
  }
  tagPos = (c == tag[0]) ? 1 : 0;
  if (inPre && tagPos == 0) {
    Serial.print(c);
  }
#endif
}

void setup() {

  Serial.begin(115200);
#if USE_LWIP == 1
  // When using lwIP, this seed randomizes port and sequence numbers. Use a true RNG if possible
  srand(analogRead(entropyPin));
#endif
  Serial.println(F("Start"));

  // TLS needs good random numbers. Without WiFi/Bluetooth running, the ESP32
  // hardware RNG needs this enabled to be truly random.
  // Note: It uses the ADC internally, so call bootloader_random_disable() before using analogRead()
  bootloader_random_enable();

  Ethernet.begin(myIP, myDNS);
  mesh.begin();

  Ethernet.set_gateway(gwIP);

  /**** TLS setup ****/
#if defined TLS_INSECURE
  client.setInsecure();
#else
  client.setCACert(ca_cert);
#endif
  // Per-read wait (ms). Keep at 0 so client.available()/read() never block waiting for data.
  // (A non-zero value would also override the handshake timeout below.)
  client.setTimeout(0);
  client.setHandshakeTimeout(30);  // seconds, for the whole TLS handshake over RF24
}

uint32_t counter = 0;
uint32_t reqTimer = 0;
uint32_t mesh_timer = 0;
uint32_t timeoutTimer = 0;

void loop() {

  // Optional: If the node needs to move around physically, or using failover nodes etc.,
  // enable address renewal
  if (millis() - mesh_timer > 12000) {  //Every 12 seconds, test mesh connectivity
    mesh_timer = millis();
    if (!mesh.ensureConnection()) {
      Serial.println("Renewal failed");
    }
  }

  // Data arrives in TLS records, so print everything that has been decrypted
  while (client.available() > 0) {
    timeoutTimer = millis();
    char c = client.read();
    filterChar(c);
    delay(5);  // Delay allows smoother flow of data, and limits impact on the mesh
    counter++;
  }

  if (client.connected() && millis() - timeoutTimer > 60000) {
    client.stop();
    reqTimer = millis();
  }

  // if the server's disconnected, stop the client:
  if (!client.connected()) {
    Serial.println();
    Serial.println(F("Disconnect. Waiting for disconnect timeout"));
    client.stop();

    // Wait 5 seconds between requests
    // Calling Ethernet.update(); is required during delays
    // to keep the stack updated
    reqTimer = millis();
    while (millis() - reqTimer < 5000) {
      Ethernet.update();
    }
    connect();
  }

  // We can do other things in the loop, but be aware that the loop will
  // briefly pause while IP data is being processed.
  Ethernet.update();
}

void connect() {
  Serial.println(F("connecting (TLS)"));
  uint32_t handshakeTimer = millis();

  // The hostname is resolved using DNS and also sent to the server (SNI) during the handshake
  if (client.connect(host, port)) {
    Serial.print(F("connected, handshake took "));
    Serial.print(millis() - handshakeTimer);
    Serial.println(F("ms"));

    resetFilter();
    counter = 0;

    // Make an HTTP request:
    // HTTP/1.0 is used so the server sends the page as-is, instead of in chunks
    // with chunk sizes mixed into the text (HTTP/1.1 "Transfer-Encoding: chunked")
    client.print(F("GET "));
    client.print(path);
    client.println(F(" HTTP/1.0"));
    client.print(F("Host: "));
    client.println(host);
    client.println(F("Connection: close"));
    client.println();
    timeoutTimer = millis();
  } else {
    // if you didn't get a connection to the server:
    Serial.println(F("connection failed"));
    // Make sure a half-open TLS session is torn down before retrying
    client.stop();
    mesh.renewAddress();
  }
}
