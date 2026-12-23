/* DNSServer: one UDP endpoint of lwIP, answered in its receive callback.
 * Written for this core (no code of arduino-esp32's). */
#include "DNSServer.h"

#include <string.h>

#include "internal/NetworkCore.h"
#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include "lwip/udp.h"

struct DNSServerGlue {
    static void onRecv(void *arg, struct udp_pcb *, struct pbuf *p, const ip_addr_t *from, u16_t port)
    {
        static_cast<DNSServer *>(arg)->answer(p, from, port);
        pbuf_free(p);
    }
};

void DNSServer::fold()
{
    _name.toLowerCase();
    if (_name.startsWith("www.")) {
        _name.remove(0, 4);
    }
}

bool DNSServer::start()
{
    NetworkInterface *ifc = Network.getDefaultInterface();
    return ifc && start(DNS_DEFAULT_PORT, _name, ifc->localIP());
}

bool DNSServer::start(uint16_t port, const String &domainName, const IPAddress &resolvedIP)
{
    ch32rv_net::start();
    stop();
    _name = domainName;
    fold();
    _ip = static_cast<uint32_t>(resolvedIP);
    _pcb = udp_new_ip_type(IPADDR_TYPE_V4);
    if (!_pcb) {
        return false;
    }
    if (udp_bind(_pcb, IP4_ADDR_ANY, port) != ERR_OK) {
        udp_remove(_pcb);
        _pcb = nullptr;
        return false;
    }
    udp_recv(_pcb, DNSServerGlue::onRecv, this);
    return true;
}

void DNSServer::stop()
{
    if (_pcb) {
        udp_remove(_pcb);
        _pcb = nullptr;
    }
}

/* The header (12 bytes), one question (name, type, class), and for an A
 * question about our name one answer that points back at the question's name. */
void DNSServer::answer(struct pbuf *p, const void *from, uint16_t port)
{
    uint8_t m[12 + 256 + 4 + 16];
    const size_t len = p->tot_len;
    if (len < 12 + 1 + 4 || len > 12 + 256 + 4) {
        return;
    }
    pbuf_copy_partial(p, m, static_cast<u16_t>(len), 0);
    if ((m[2] & 0x80) || m[4] != 0 || m[5] != 1) {
        return;   /* a response, or not exactly one question */
    }
    /* The question's name, as dotted lower case text. */
    char name[256];
    size_t n = 0, at = 12;
    for (;;) {
        const uint8_t l = at < len ? m[at] : 0xFF;
        if (l == 0) {
            at++;
            break;
        }
        if (l > 63 || at + 1 + l >= len || n + 1u + l >= sizeof(name)) {
            return;   /* a compressed, broken or too long name */
        }
        if (n) {
            name[n++] = '.';
        }
        for (uint8_t i = 0; i < l; i++) {
            const char c = static_cast<char>(m[at + 1 + i]);
            name[n++] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
        }
        at += 1u + l;
    }
    name[n] = 0;
    if (at + 4 > len) {
        return;
    }
    const uint16_t type = static_cast<uint16_t>(m[at] << 8 | m[at + 1]);
    const uint16_t cls = static_cast<uint16_t>(m[at + 2] << 8 | m[at + 3]);
    size_t end = at + 4;   /* anything after the question (EDNS) is dropped */
    const char *asked = strncmp(name, "www.", 4) ? name : name + 4;
    const bool ours = _name == "*" || _name == asked;
    const bool query = (m[2] & 0x78) == 0;

    m[2] = static_cast<uint8_t>(0x84 | (m[2] & 0x01));   /* response, authoritative, RD as asked */
    m[3] = 0;
    memset(m + 6, 0, 6);
    if (!query) {
        m[3] = static_cast<uint8_t>(DNSReplyCode::NotImplemented);
    } else if (!ours) {
        m[3] = _error;
    } else if (type == 1 && cls == 1) {
        m[7] = 1;
        const uint8_t a[16] = { 0xC0, 0x0C, 0, 1, 0, 1, static_cast<uint8_t>(_ttl >> 24), static_cast<uint8_t>(_ttl >> 16),
                                static_cast<uint8_t>(_ttl >> 8), static_cast<uint8_t>(_ttl), 0, 4,
                                static_cast<uint8_t>(_ip), static_cast<uint8_t>(_ip >> 8),
                                static_cast<uint8_t>(_ip >> 16), static_cast<uint8_t>(_ip >> 24) };
        memcpy(m + end, a, 16);
        end += 16;
    }
    struct pbuf *out = pbuf_alloc(PBUF_TRANSPORT, static_cast<u16_t>(end), PBUF_RAM);
    if (!out) {
        return;
    }
    memcpy(out->payload, m, end);
    udp_sendto(_pcb, out, static_cast<const ip_addr_t *>(from), port);
    pbuf_free(out);
}
