
/*
 RF24Client.h - Arduino implementation of a uIP wrapper class.
 lwIP - Copyright (c) 2025 tmrh20@gmail.com, github.com/TMRh20
 uIP - Copyright (c) 2014 tmrh20@gmail.com, github.com/TMRh20
 uIP - Copyright (c) 2013 Norbert Truchsess <norbert.truchsess@t-online.de>
 All rights reserved.
 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
  */

#ifndef RF24CLIENT_H
#define RF24CLIENT_H

#if (defined __GNUC__ && __GNUC__ < 5 && !defined __clang__) || !defined __has_include
    #include <Print.h>
    #include <Client.h>
#else
    #if __has_include(<Print.h>)
        #include <Print.h>
        #include <Client.h>
    #elif __has_include("Print.h")
        #include "Print.h"
        #include "Client.h"
    #else
        #include <Arduino.h>
    #endif
#endif

//#define UIP_SOCKET_DATALEN UIP_TCP_MSS
//#define UIP_SOCKET_NUMPACKETS UIP_RECEIVE_WINDOW/UIP_TCP_MSS+1
//#ifndef UIP_SOCKET_NUMPACKETS
//#define UIP_SOCKET_NUMPACKETS 5
//#endif

#if USE_LWIP < 1
    #define UIP_CLIENT_CONNECTED    0x10
    #define UIP_CLIENT_CLOSE        0x20
    #define UIP_CLIENT_REMOTECLOSED 0x40
    #define UIP_CLIENT_RESTART      0x80
    #define UIP_CLIENT_STATEFLAGS   (UIP_CLIENT_CONNECTED | UIP_CLIENT_CLOSE | UIP_CLIENT_REMOTECLOSED | UIP_CLIENT_RESTART)
    #define UIP_CLIENT_SOCKETS      ~UIP_CLIENT_STATEFLAGS

/**
 * @warning <b> This is used internally and should not be accessed directly by users </b>
 */
typedef struct
{
    uint8_t state;
    uint8_t packets_in[UIP_SOCKET_NUMPACKETS];
    /** The local TCP port, in network byte order. */
    uint16_t lport;
} uip_userdata_closed_t;

/**
 * Data structure for holding per connection data
 * @warning <b> This is used internally and should not be accessed directly by users </b>
 */
typedef struct __attribute__((__packed__))
{
    bool hold;
    bool packets_in;
    bool packets_out;
    bool windowOpened;
    uint8_t state;
    uint16_t in_pos;
    uint16_t out_pos;
    uint16_t dataCnt;
    #if UIP_CLIENT_TIMER >= 0
    uint32_t timer;
    #endif
    uint32_t restartTime;
    uint32_t restartInterval;
    #if UIP_CONNECTION_TIMEOUT > 0
    uint32_t connectTimeout;
    uint32_t connectTimer;
    #endif
    uint8_t myData[OUTPUT_BUFFER_SIZE];
} uip_userdata_t;
#elif USE_LWIP == 1
    #include "RF24Network_config.h"
    #define INCOMING_DATA_SIZE ((MAX_PAYLOAD_SIZE * 2) > TCP_WND ? (MAX_PAYLOAD_SIZE * 2) : TCP_WND) //Set incoming data size to 2 * the RF24Network MAX_PAYLOAD_SIZE or TCP Window size, whichever is bigger

    // ESP32 and ESP8266 use internal IP stack
    #ifndef ETHERNET_USING_LWIP_ARDUINO
        #define LWIP_DNS 1
extern "C" {
        #include "lwip/tcp.h"
        #include "lwip/tcpip.h"
        #include "lwip/raw.h"
}
    #else
        #include <lwIP_Arduino.h>
        #include "lwip/include/lwip/tcp.h"
        #include "lwip/include/lwip/raw.h"
    #endif
#endif

class RF24Client : public Client
{

public:
    /** Basic constructor */
    RF24Client();

    /**
     * Establish a connection to a specified IP address and port
     * @return Returns 1 if connected, 0 on any failure
     */
    int connect(IPAddress ip, uint16_t port);

    /**
     * Establish a connection to a given hostname and port
     * @note With slower devices < 50Mhz, or if using the uIP stack, UDP must be enabled in uip-conf.h for DNS lookups to work
     *
     * @note Tip: DNS lookups generally require a buffer size of 250-300 bytes or greater.
     * Lookups will generally return responses with a single A record if using hostnames like
     * "www.google.com" instead of "google.com" which works well with the default buffer size
     * @return Returns 1 if connected, 0 on any failure
     */
    int connect(const char* host, uint16_t port);

    /**
     * Read available data into a buffer
     * @code
     * uint8_t buf[size];
     * client.read(buf,size);
     * @endcode
     */
    int read(uint8_t* buf, size_t size);

    /**
     * Read data one byte at a time
     * @code
     * char c = client.read();
     * @endcode
     */
    int read();

    /** Disconnects from the current active connection */
    void stop();

    /**
     * Indicates whether the client is connected or not
     * When using slower devices < 50MHz (uIP stack) there is a default connection timeout of 45 seconds. If data is not received or sent successfully
     * within that timeframe the client will be disconnected.
     * With faster devices > 50Mhz (lwIP stack), there is NO default timeout once connected. Use setConnectionTimeout() to set one, or utilize
     * application side timeouts to disconnect as necessary after a connection has been established.
     */
    uint8_t connected();

    /**
     * Set the timeout in mS for outgoing connections. Applies to all clients, so call it before connect().
     *
     * - connect() gives up if the connection is not established within this time
     * - Once connected, the connection is closed if no data is received or acknowledged for this long. Data that was already
     * received can still be read.
     *
     * Set to 0 for the defaults: connect() waits 5 seconds and established connections do not time out. With the uIP stack, 0 makes
     * connect() wait UIP_CONNECTION_TIMEOUT, and established connections do not time out.
     *
     * @note With lwIP the timeout is checked every 500mS, so connections can stay open slightly longer than requested.
     * @note With the uIP stack, the default is UIP_CONNECTION_TIMEOUT (45 seconds), and this has no effect if that is set to 0 in uip-conf.h
     * @note On Zephyr based boards (Arduino Uno Q etc.) this only affects connect()
     * @note Time spent on DNS lookups is not included. Use RF24Server::setTimeout() for incoming connections.
     * @code
     * client.setConnectionTimeout(10000);
     * if (client.connect(server, 80)) {
     * @endcode
     */
    static void setConnectionTimeout(uint32_t timeout);

    /**
     * Write a single byte of data to the stream
     * @note This will write an entire TCP payload with only 1 byte in it
     */
    size_t write(uint8_t);

    /** Write a buffer of data, to be sent in a single TCP packet */
    size_t write(const uint8_t* buf, size_t size);

    /**
     * Indicates whether data is available to be read by the client.
     * @return Returns the number of bytes available to be read
     * @note Calling client or server available() keeps the IP stack and RF24Network layer running, so needs to be called regularly,
     * even when disconnected or delaying for extended periods.
     */
    int available();

    /**
     * Wait Available
     *
     * Helps to ensure all incoming data has been received, prior to writing data back to the client, etc.
     *
     * Indicates whether data is available to be read by the client, after waiting a maximum period of time.
     * @return Returns the number of bytes available to be read or 0 if timed out
     * @note Calling client or server available() keeps the IP stack and RF24Network layer running, so needs to be called regularly,
     * even when disconnected or delaying for extended periods.
     */
    int waitAvailable(uint32_t timeout = 750);

    /** Read a byte from the incoming buffer without advancing the point of reading */
    int peek();

    /** Flush all incoming client data from the current connection/buffer */
    void flush();

    using Print::write;

    operator bool();
    virtual bool operator==(const EthernetClient&);
    virtual bool operator!=(const EthernetClient& rhs)
    {
        return !this->operator==(rhs);
    };

protected:
#if USE_LWIP < 1
    static uip_userdata_t all_data[UIP_CONNS];
#elif USE_LWIP == 1

    /**
     * Connection state structure, used internally to monitor the state of connections
     */
    struct ConnectState
    {
        ConnectState* nextWaiting = nullptr;
        bool waiting = false;

        volatile bool backlogWasAccepted = false;
        volatile bool stateActiveID = 0;
        volatile err_t result = 0;

        volatile uint32_t connectTimestamp = millis();
        volatile uint32_t sConnectionTimeout = serverConnectionTimeout;
        volatile uint32_t serverTimer = millis();
        volatile uint32_t clientTimer = millis();
        volatile uint32_t closeTimer = millis();
        volatile uint32_t identifier = 0;

        volatile bool connected = false;

    } __attribute__((packed));

    /** Connection states */
    static ConnectState* gState[2];

    /** Used internally when data is ACKed */
    static err_t sent_callback(void* arg, struct tcp_pcb* tpcb, uint16_t len);
    /** Used internally for receiving data via the client functions */
    static err_t recv_callback(void* arg, struct tcp_pcb* tpcb, struct pbuf* p, err_t err);
    /** Used internally for receiving data via the server functions */
    static err_t srecv_callback(void* arg, struct tcp_pcb* tpcb, struct pbuf* p, err_t err);
    /** Used internally when there is an error */
    static void error_callback(void* arg, err_t err);

    static bool activeState;

#endif

private:
    static uint32_t clientConnectionTimeout;

#if USE_LWIP < 1

    RF24Client(struct uip_conn* _conn);
    RF24Client(uip_userdata_t* conn_data);

    uip_userdata_t* data;

    static int _available(uip_userdata_t*);
    static uip_userdata_t* _allocateData();
    static size_t _write(uip_userdata_t*, const uint8_t* buf, size_t size);

    friend void serialip_appcall(void);
    friend void uip_log(char* msg);

#elif USE_LWIP == 1
    RF24Client(uint32_t data);
    RF24Client(uint8_t data);
    uint8_t* data;

    uint32_t connectionId = 0;
    bool ownsConnection() const;
    static size_t _write(uint8_t* data, const uint8_t* buf, size_t size);
    static int _available(uint8_t* data);

    static err_t accept(void* arg, struct tcp_pcb* tpcb, err_t err);
    static err_t closed(void* arg, struct tcp_pcb* tpcb, err_t err);
    static err_t closed_port(void* arg, struct tcp_pcb* tpcb);
    static err_t closeConn(void* arg, struct tcp_pcb* tpcb);
    static err_t serverTimeouts(void* arg, struct tcp_pcb* tpcb);
    static err_t clientTimeouts(void* arg, struct tcp_pcb* tpcb);
    static err_t on_connected(void* arg, struct tcp_pcb* tpcb, err_t err);
    static err_t blocking_write(struct tcp_pcb* pcb, ConnectState* fstate, const char* data, size_t len);
    static void dnsCallback(const char* name, const ip_addr_t* ipaddr, void* callback_arg);
    static void _stop();

    static uint32_t serverConnectionTimeout;
    static uint16_t dataSize[2];
    static struct tcp_pcb* myPcb; // = nullptr;//tcp_new();// = nullptr;//tcp_new();

    static char* incomingData[2];
    static uint32_t simpleCounter;
    static int32_t accepts;
    static ConnectState* waitingHead;
    static void removeWaiting(ConnectState* state);

#elif USE_LWIP == 2
    RF24Client(uint32_t data);
    RF24Client(uint8_t data);
    uint8_t* data;

    static size_t _write(uint8_t* data, const uint8_t* buf, size_t size);
    static int _available(uint8_t* data);
    static uint32_t serverConnectionTimeout;
    static int _socket;
    int _lastError;
    static RF24Client* g_rf24client_instance;
    static uint8_t peekBuffer[64];
    bool connectionEstablished;

#endif

    friend class RF24EthernetClass;
    friend class RF24Server;
};

#endif // RF24CLIENT_H