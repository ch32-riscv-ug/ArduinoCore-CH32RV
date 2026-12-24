/* The connection behind NetworkClient, shared with NetworkServer. Internal. */
#pragma once
#include <stdint.h>
#include "lwip/tcp.h"

/* Received data not read yet: pieces of the heap, as much as has arrived. */
struct NetworkRxChunk {
    NetworkRxChunk *next;
    uint16_t size;                   /* of data[] */
    uint16_t used;                   /* bytes written into it */
    uint8_t data[];
};

/* The least a chunk holds: what a peer sends byte by byte fills one before the next is taken. */
constexpr uint16_t NETWORK_RX_CHUNK_MIN = 240;

struct NetworkTcpConnection {
    struct tcp_pcb *pcb = nullptr;   /* nullptr once lwIP freed it (closed, reset, aborted) */
    NetworkRxChunk *rx = nullptr, *rxLast = nullptr;
    uint16_t rxHead = 0;             /* bytes of the first chunk already read */
    uint16_t rxCount = 0;            /* bytes to read in all the chunks; TCP's window keeps it to TCP_WND */
    uint8_t refs = 1;
    bool noMemory = false;           /* data waits in lwIP since noMemoryAt: no heap for a chunk */
    uint32_t noMemoryAt = 0;
    bool connecting = false;
    bool established = false;
    bool peerClosed = false;         /* FIN received; what is in rx is the rest */
    int8_t error = 0;                /* the lwIP error that ended it, if any */

    /* A connection for pcb (accepted or about to connect): callbacks attached. */
    static NetworkTcpConnection *attach(struct tcp_pcb *pcb);
    bool store(const struct pbuf *p);   /* a copy of p behind what waits; false, with nothing taken: no heap */
    void take(uint8_t *buf, uint16_t n);    /* the first n of rxCount, into buf (nullptr: dropped) */
    void retain() { refs++; }
    void release();                  /* the last release closes and frees */
    void close();                    /* graceful; aborts if lwIP has no memory for the FIN */
};
