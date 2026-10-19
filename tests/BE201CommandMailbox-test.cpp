#include "itlwm/hal_iwx/BE201CommandMailbox.hpp"
#include <cassert>
#include <cstdio>
int main() {
    BE201CommandMailbox box; BE201CommandMailbox::Ticket ticket{}, newer{};
    BE201CommandMailbox::Command command{}; unsigned checks = 0; int status = -1;
    uint8_t secret[80]; memset(secret, 0xa5, sizeof(secret));
    assert(!box.enqueue(0x18, 5, secret, 80, ticket)); box.start();
    for (unsigned i = 0; i < 131072; ++i) {
        assert(box.enqueue(0x18, 5, secret, 80, ticket));
        assert(!box.enqueue(0x18, 5, secret, 80, newer));
        assert(box.take(i & 65535, command));
        assert(!memcmp(command.payload, secret, 80));
        assert(!box.complete(ticket.epoch - 1, i & 65535, 0x18, 5, 0));
        assert(!box.complete(ticket.epoch, (i + 1) & 65535, 0x18, 5, 0));
        assert(!box.complete(ticket.epoch, i & 65535, 0x17, 5, 0));
        assert(!box.complete(ticket.epoch, i & 65535, 0x18, 4, 0));
        assert(box.complete(ticket.epoch, i & 65535, 0x18, 5, i & 1));
        assert(!box.complete(ticket.epoch, i & 65535, 0x18, 5, 0));
        assert(box.consume(ticket, status) && status == int(i & 1));
        assert(!box.consume(ticket, status)); checks += 12;
        be201_airport::wipe(&command, sizeof(command));
    }
    assert(box.enqueue(0x18, 5, secret, 80, ticket)); box.abandon(ticket);
    assert(box.currentState() == BE201CommandMailbox::Idle);
    assert(box.enqueue(0x18, 5, secret, 80, ticket)); assert(box.take(27, command)); box.abandon(ticket);
    assert(box.currentState() == BE201CommandMailbox::Abandoned);
    assert(!box.enqueue(0x18, 5, secret, 80, newer));
    assert(box.complete(ticket.epoch, 27, 0x18, 5, 0)); assert(!box.consume(ticket, status));
    assert(box.enqueue(0x18, 5, secret, 80, ticket)); assert(box.take(28, command)); box.stop();
    assert(!box.enqueue(0x18, 5, secret, 80, newer)); box.verifiedShutdown(); box.start();
    assert(box.enqueue(0x18, 5, secret, 80, newer)); assert(box.take(28, command));
    assert(!box.complete(ticket.epoch, 28, 0x18, 5, 0));
    assert(box.complete(newer.epoch, 28, 0x18, 5, 0)); assert(box.consume(newer, status));
    uint8_t scan[1948]; memset(scan, 0x5a, sizeof(scan));
    assert(box.enqueue(13, 1, scan, sizeof(scan), ticket)); assert(box.take(29, command));
    assert(command.bytes == sizeof(scan) && !memcmp(command.payload, scan, sizeof(scan)));
    uint8_t queueReply[8] = {7, 0, 0, 0, 0, 0, 0, 0};
    assert(!box.complete(ticket.epoch, 29, 13, 1, 0, queueReply, 513));
    assert(!box.complete(ticket.epoch, 29, 13, 1, 0, nullptr, 8));
    assert(box.complete(ticket.epoch, 29, 13, 1, 0, queueReply, 8));
    memset(queueReply, 0xff, sizeof(queueReply)); // caller/RBD may change after completion
    BE201CommandMailbox::Response reply{};
    assert(box.consume(ticket, status, &reply) && reply.bytes == 8 && reply.payload[0] == 7 && reply.payload[1] == 0);
    assert(box.enqueue(0, 2, nullptr, 0, ticket)); assert(box.take(30, command));
    assert(command.bytes == 0); assert(box.complete(ticket.epoch, 30, 0, 2, 5));
    assert(box.consume(ticket, status, &reply) && status == 5 && !reply.bytes);
    assert(!box.enqueue(0, 2, nullptr, 1, ticket));
    assert(!box.enqueue(0, 2, scan, BE201CommandMailbox::MaxCommandBytes + 1, ticket));
    be201_airport::wipe(&command, sizeof(command)); be201_airport::wipe(secret, sizeof(secret));
    printf("BE201 command mailbox checks passed: %u; timeout, cancellation, sequence wrap, epoch and ACK failures\n", checks + 20);
}
