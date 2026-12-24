/* ArduinoOTA: a new sketch over the network, from the IDE's network port or
 * `ch32rv ota flash`. The names are arduino-esp32's ArduinoOTA; the code and
 * the protocol are this core's own.
 *
 *     ArduinoOTA.setPassword("secret");     // optional
 *     ArduinoOTA.begin();                   // after the network has started
 *     void loop() { ArduinoOTA.handle(); }
 *
 * The image goes to Update (staged behind the sketch, checked, installed at
 * the restart), so what Update says about sizes, Tools > Remote Update and
 * going back to the sketch before holds here.
 *
 * The protocol (UDP, port 3232, little endian; the PC asks, the board answers
 * every request, and the PC sends again what got no answer):
 *
 *   request  "CHO1" op tag ...       answer "CHO1" op|0x80 tag status ...
 *   0 HELLO                          capacity u32, flags u8 (1: password),
 *                                    hostname\0, "<series>/<part>"\0,
 *                                    start u32, limit u32, length u32,
 *                                    crc u32, state u8, rollback u8,
 *                                    window u8
 *   1 BEGIN size u32, crc u32,       status 1 and a nonce[32] when a password
 *           sha256[32] [, mac[32]]   is set and no mac came; else 0 and the
 *                                    next offset u32
 *   2 DATA offset u32, <= 1024 B     the next offset u32 (a piece that is not
 *                                    the next one is only answered)
 *   3 END                            0: checked, restarts 300 ms later
 *
 * status: 0 ok, 1 a password is needed, 2 wrong password, 3 bad request,
 * 4 the flash or the image's check failed. mac = HMAC-SHA256(password,
 * nonce | size | crc | sha256). A broadcast HELLO finds the boards. HELLO's
 * start is what an image file holds before the sketch (the Remote Update
 * loader), limit the most a sketch may be (0: not known), length and crc the
 * running sketch's (CRC-32/MPEG-2 from start on), state Update's (0 confirmed,
 * 1 on trial, 0xFF neither), window the pieces it takes at once (0: not said).
 *
 * Not here (arduino-esp32 has them): setPasswordHash() (an MD5 of the
 * password; here the password signs with SHA-256), setMdnsEnabled() (the
 * boards are found by a UDP broadcast), setPartitionLabel(), U_SPIFFS.
 * espota.py does not speak this protocol. */
#pragma once

#include <Arduino.h>
#include <CH32RV.h>
#include <Network.h>
#include <Update.h>

typedef enum {
    OTA_AUTH_ERROR,       /* a wrong password */
    OTA_BEGIN_ERROR,      /* Update.begin() refused (too large, no room) */
    OTA_CONNECT_ERROR,    /* not used here: the PC connects to nothing */
    OTA_RECEIVE_ERROR,    /* a write failed, or no piece came for the timeout */
    OTA_END_ERROR         /* the image did not pass its checks */
} ota_error_t;

class ArduinoOTAClass {
public:
    typedef CH32RVCallback<void()> THandlerFunction;
    typedef CH32RVCallback<void(ota_error_t)> THandlerFunction_Error;
    typedef CH32RVCallback<void(unsigned int, unsigned int)> THandlerFunction_Progress;

    /* The UDP port (3232). Before begin(). */
    ArduinoOTAClass &setPort(uint16_t port) { _port = port; return *this; }
    /* The name the board answers with (32 characters). Without one, the
     * network's hostname, or "ch32rv" when that is not set either. The text
     * is copied. */
    ArduinoOTAClass &setHostname(const char *name);
    String getHostname() const;
    /* An upload must be signed with this password. NULL or "": none. The
     * text must stay valid (it is not copied). */
    ArduinoOTAClass &setPassword(const char *password);     /* ArduinoOTAAuth.cpp */
    /* false: after a good upload onEnd() runs and nothing else; the sketch
     * calls Update.restart() itself. */
    ArduinoOTAClass &setRebootOnSuccess(bool reboot) { _reboot = reboot; return *this; }
    /* An upload with no piece for this long is given up (10000 ms). */
    ArduinoOTAClass &setTimeout(int ms) { _timeout = (uint32_t)ms; return *this; }

    ArduinoOTAClass &onStart(THandlerFunction fn) { _onStart = fn; return *this; }
    /* The image is in and checked. With a USB device running, end it here
     * (USBDevice.end()): the restart that installs does not answer the host. */
    ArduinoOTAClass &onEnd(THandlerFunction fn) { _onEnd = fn; return *this; }
    ArduinoOTAClass &onProgress(THandlerFunction_Progress fn) { _onProgress = fn; return *this; }
    ArduinoOTAClass &onError(THandlerFunction_Error fn) { _onError = fn; return *this; }

    /* Start listening. The network is started by the sketch (ETH.begin(),
     * ...); this does not wait for an address. */
    void begin();
    void end();
    /* In loop(): at most one request a call, so the sketch's own work - and
     * its watchdog - goes on between the pieces of an upload. */
    void handle();
    /* What is being updated: always U_FLASH. */
    int getCommand() const { return U_FLASH; }

    struct Auth {
        virtual const uint8_t *nonce() = 0;
        /* head: size, crc, sha256 (40 bytes). */
        virtual bool allowed(const uint8_t *head, const uint8_t *mac) = 0;
        virtual void add(const uint8_t *data, size_t len) = 0;
        virtual bool good() = 0;
    };

private:
    void answer(uint8_t op, uint8_t status, const void *data, size_t len);
    void hello(uint8_t op);
    void fail(ota_error_t error);
    uint8_t finish();

    NetworkUDP _udp;
    Auth *_auth = nullptr;
    char _name[33] = {0};
    uint16_t _port = 3232;
    uint16_t _pcPort = 0;
    uint32_t _pc = 0;
    uint32_t _size = 0, _crc = 0, _next = 0;
    uint32_t _at = 0;                 /* the last piece, or the good END */
    uint32_t _timeout = 10000;
    uint8_t _tag = 0;
    bool _begun = false, _open = false, _done = false, _reboot = true;
    THandlerFunction _onStart = nullptr, _onEnd = nullptr;
    THandlerFunction_Progress _onProgress = nullptr;
    THandlerFunction_Error _onError = nullptr;
};

extern ArduinoOTAClass ArduinoOTA;
