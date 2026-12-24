/* See ArduinoOTA.h. */
#include "ArduinoOTA.h"

#include <string.h>

extern "C" {
#include "internal/ch32rv_service.h"
#include "internal/ch32rv_update.h"
}

ArduinoOTAClass ArduinoOTA;

namespace {

enum : uint8_t { OP_HELLO, OP_BEGIN, OP_DATA, OP_END };
enum : uint8_t { ST_OK, ST_NEED_AUTH, ST_DENIED, ST_BAD, ST_FLASH };

const size_t HEAD = 6;            /* "CHO1", op, tag */
const size_t PIECE = 1024;        /* the most a DATA carries */
const uint32_t RESTART_MS = 300;  /* after a good END: its answer leaves first */

#define OTA_STR2(x) #x
#define OTA_STR(x) OTA_STR2(x)
const char CHIP[] = OTA_STR(CH32RV_SERIES_ID) "/" OTA_STR(CH32RV_PART_ID);

void put32(uint8_t *at, uint32_t value)
{
    memcpy(at, &value, 4);
}

uint32_t get32(const uint8_t *at)
{
    uint32_t value;
    memcpy(&value, at, 4);
    return value;
}

}  // namespace

ArduinoOTAClass &ArduinoOTAClass::setHostname(const char *name)
{
    strncpy(_name, name ? name : "", sizeof _name - 1);
    _name[sizeof _name - 1] = 0;
    return *this;
}

String ArduinoOTAClass::getHostname() const
{
    if (_name[0]) {
        return String(_name);
    }
    const char *network = Network.getHostname();
    return String(network && network[0] ? network : "ch32rv");
}

void ArduinoOTAClass::begin()
{
    if (!_begun) {
        _begun = _udp.begin(_port);
    }
}

void ArduinoOTAClass::end()
{
    if (_open) {
        Update.abort();
    }
    _udp.stop();
    _begun = _open = _done = false;
}

void ArduinoOTAClass::answer(uint8_t op, uint8_t status, const void *data, size_t len)
{
    const uint8_t head[7] = {'C', 'H', 'O', '1', (uint8_t)(op | 0x80u), _tag, status};
    _udp.beginPacket(_udp.remoteIP(), _udp.remotePort());
    _udp.write(head, sizeof head);
    if (len) {
        _udp.write(static_cast<const uint8_t *>(data), len);
    }
    _udp.endPacket();
}

void ArduinoOTAClass::hello(uint8_t op)
{
    uint8_t out[5 + 33 + sizeof CHIP + 19];
    const String name = getHostname();
    size_t n = name.length() > 32 ? 32 : name.length();
    put32(out, (uint32_t)Update.capacity());
    out[4] = _auth ? 1 : 0;
    memcpy(out + 5, name.c_str(), n);
    out[5 + n] = 0;
    n += 6;
    memcpy(out + n, CHIP, sizeof CHIP);
    n += sizeof CHIP;
    put32(out + n, ch32rv_update_image_start());
    put32(out + n + 4, ch32rv_update_sketch_limit());
    put32(out + n + 8, ch32rv_update_running_length());
    put32(out + n + 12, ch32rv_update_running_crc32());
    out[n + 16] = ch32rv_update_state();
    out[n + 17] = ch32rv_update_can_rollback() ? 1 : 0;
    out[n + 18] = 0;                /* window: not said */
    answer(op, ST_OK, out, n + 19);
}

void ArduinoOTAClass::fail(ota_error_t error)
{
    if (_open) {
        Update.abort();
        _open = false;
    }
    if (_onError) {
        _onError(error);
    }
}

uint8_t ArduinoOTAClass::finish()
{
    if (_next != _size) {
        return ST_BAD;              /* pieces are missing: the PC goes on sending */
    }
    if (_auth && !_auth->good()) {
        fail(OTA_END_ERROR);
        return ST_BAD;
    }
    if (!Update.end()) {
        _open = false;
        fail(OTA_END_ERROR);
        return ST_FLASH;
    }
    if (Update.crc32() != _crc) {
        Update.cancelPending();
        _open = false;
        fail(OTA_END_ERROR);
        return ST_BAD;
    }
    _open = false;
    _done = true;
    _at = millis();
    if (_onEnd) {
        _onEnd();
    }
    return ST_OK;
}

void ArduinoOTAClass::handle()
{
    if (!_begun) {
        return;
    }
    if (_done && _reboot && millis() - _at > RESTART_MS) {
        Update.restart();
    }
    if (_open && millis() - _at > _timeout) {
        fail(OTA_RECEIVE_ERROR);
    }
    const int length = _udp.parsePacket();
    if (length <= 0) {
        return;
    }
    /* The image's bytes sit at offset 10 of a DATA: 2 bytes in front make them word aligned for the flash. */
    uint32_t words[(2 + HEAD + 4 + PIECE + 3) / 4];
    uint8_t *packet = reinterpret_cast<uint8_t *>(words) + 2;
    if ((size_t)length < HEAD || (size_t)length > HEAD + 4 + PIECE) {
        return;
    }
    _udp.read(packet, (size_t)length);
    if (memcmp(packet, "CHO1", 4) != 0) {
        return;
    }
    const uint8_t op = packet[4];
    _tag = packet[5];
    const uint8_t *body = packet + HEAD;
    const size_t n = (size_t)length - HEAD;
    const bool mine = _open && _udp.remotePort() == _pcPort && (uint32_t)_udp.remoteIP() == _pc;

    if (op == OP_HELLO) {
        hello(op);
    } else if (op == OP_BEGIN && n >= 40 && !_done) {
        /* The same BEGIN again from the same PC is a copy of the one already answered. */
        if (!(mine && get32(body) == _size && get32(body + 4) == _crc)) {
            if (_auth && n < 72) {
                answer(op, ST_NEED_AUTH, _auth->nonce(), 32);
                return;
            }
            if (_auth && !_auth->allowed(body, body + 40)) {
                answer(op, ST_DENIED, nullptr, 0);
                if (_onError) {
                    _onError(OTA_AUTH_ERROR);
                }
                return;
            }
            if (_open) {
                Update.abort();
                _open = false;
            }
            _size = get32(body);
            _crc = get32(body + 4);
            if (_onStart) {
                _onStart();
            }
            if (!Update.begin(_size)) {
                answer(op, ST_FLASH, nullptr, 0);
                fail(OTA_BEGIN_ERROR);
                return;
            }
            _open = true;
            _next = 0;
            _pc = (uint32_t)_udp.remoteIP();
            _pcPort = _udp.remotePort();
            _at = millis();
        }
        uint8_t next[4];
        put32(next, _next);
        answer(op, ST_OK, next, 4);
    } else if (op == OP_DATA && mine && n > 4) {
        const uint32_t offset = get32(body);
        const size_t count = n - 4;
        if (offset == _next && count <= _size - _next) {
            /* A flash page at a time, the system services (the IP stack) run between: the frames that come
             * meanwhile leave the MAC's few receive buffers. */
            const uint8_t *data = body + 4;
            for (size_t done = 0; done < count;) {
                const size_t step = count - done > 256 ? 256 : count - done;
                if (Update.write(const_cast<uint8_t *>(data + done), step) != step) {
                    answer(op, ST_FLASH, nullptr, 0);
                    fail(OTA_RECEIVE_ERROR);
                    return;
                }
                done += step;
                if (ch32rv_services_run) {
                    ch32rv_services_run();
                }
            }
            if (_auth) {
                _auth->add(data, count);
            }
            _next += (uint32_t)count;
            _at = millis();
            if (_onProgress) {
                _onProgress(_next, _size);
            }
        }
        uint8_t next[4];
        put32(next, _next);
        answer(op, ST_OK, next, 4);
    } else if (op == OP_END && (mine || _done)) {
        answer(op, _done ? ST_OK : finish(), nullptr, 0);
    } else {
        answer(op, ST_BAD, nullptr, 0);
    }
}
