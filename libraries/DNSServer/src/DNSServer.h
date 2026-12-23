/* DNSServer: answer DNS questions for one name, or for every name, with one
 * address (arduino-esp32's DNSServer: the same names). For a board that hands
 * out addresses itself (dhcpServer() on an Ethernet link or the USB network
 * device): its page opens by name, or, answering every name, whatever the
 * PC asks for leads to it.
 *
 *     DNSServer dns;
 *     dns.start(53, "*", ETH.localIP());      // "*": every name
 *
 * Answers A questions (IPv4) in the Network library's background work:
 * nothing to call from loop(). Other names get the error reply code
 * (NonExistentDomain unless changed); other question types an empty answer. */
#pragma once

#include <Arduino.h>
#include <Network.h>

#define DNS_DEFAULT_PORT 53

enum class DNSReplyCode {
    NoError = 0,
    FormError = 1,
    ServerFailure = 2,
    NonExistentDomain = 3,
    NotImplemented = 4,
    Refused = 5,
    YXDomain = 6,
    YXRRSet = 7,
    NXRRSet = 8
};

struct udp_pcb;
struct pbuf;

class DNSServer {
public:
    DNSServer() {}
    explicit DNSServer(const String &domainName) : _name(domainName) { fold(); }
    ~DNSServer() { stop(); }
    DNSServer(const DNSServer &) = delete;
    DNSServer &operator=(const DNSServer &) = delete;

    /* domainName "*": every name. A leading "www." is not looked at. */
    bool start(uint16_t port, const String &domainName, const IPAddress &resolvedIP);
    /* Port 53, the name given to the constructor ("*" when none), the
     * default interface's address. */
    bool start();
    void stop();
    bool isUp() { return _pcb != nullptr; }
    bool isCaptive() { return _name == "*"; }

    void setErrorReplyCode(const DNSReplyCode &replyCode) { _error = static_cast<uint8_t>(replyCode); }
    void setTTL(const uint32_t &ttl) { _ttl = ttl; }
    /* Nothing to do: answers are sent as questions arrive. */
    void processNextRequest() {}

private:
    void fold();
    void answer(struct pbuf *p, const void *from, uint16_t port);
    friend struct DNSServerGlue;
    struct udp_pcb *_pcb = nullptr;
    String _name = "*";
    uint32_t _ip = 0;
    uint32_t _ttl = 60;
    uint8_t _error = static_cast<uint8_t>(DNSReplyCode::NonExistentDomain);
};
