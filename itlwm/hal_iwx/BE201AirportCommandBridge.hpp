// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201CommandMailbox.hpp"
#include <IOKit/IOCommandGate.h>
#include <kern/clock.h>

// One serialized firmware command lane shared by state changes and key callbacks.
// HAL owns this object and cancels/joins its worker before destroying it.
class BE201AirportCommandBridge {
    BE201CommandMailbox mailbox;
    IOSimpleLock *lock = nullptr;
    IOCommandGate *gate = nullptr;
    unsigned waiters = 0;
    struct Request { BE201AirportCommandBridge *bridge; uint8_t opcode, group;
        const void *payload; unsigned bytes; int result; BE201CommandMailbox::Response *response; };
    struct Reply { BE201AirportCommandBridge *bridge; uint64_t epoch;
        unsigned sequence; uint8_t opcode, group; int status; bool accepted; const void *payload; unsigned bytes; };
    static IOReturn exchangeGated(OSObject *, void *argument, void *, void *, void *) {
        auto request = static_cast<Request *>(argument); auto self = request->bridge;
        if (!request->group || request->bytes>BE201CommandMailbox::MaxCommandBytes ||
            (request->bytes && !request->payload)) { request->result=EINVAL;return kIOReturnSuccess; }
        BE201CommandMailbox::Ticket ticket{};
        ++self->waiters;
        AbsoluteTime deadline;
        clock_interval_to_deadline(3, kSecondScale, reinterpret_cast<uint64_t *>(&deadline));
        IOInterruptState state;
        for (;;) {
            state = IOSimpleLockLockDisableInterrupt(self->lock);
            bool accepting = self->mailbox.isAccepting();
            bool queued = self->mailbox.enqueue(request->opcode, request->group,
                request->payload, request->bytes, ticket);
            IOSimpleLockUnlockEnableInterrupt(self->lock, state);
            if (queued) break;
            if (!accepting) { request->result=ENXIO;--self->waiters;return kIOReturnSuccess; }
            if (self->gate->commandSleep(&self->mailbox,deadline,THREAD_UNINT)!=THREAD_AWAKENED) {
                request->result=ETIMEDOUT;--self->waiters;return kIOReturnSuccess;
            }
        }
        clock_interval_to_deadline(3, kSecondScale, reinterpret_cast<uint64_t *>(&deadline));
        for (;;) {
            state = IOSimpleLockLockDisableInterrupt(self->lock);
            bool done = self->mailbox.consume(ticket, request->result, request->response);
            bool active = self->mailbox.active(ticket);
            IOSimpleLockUnlockEnableInterrupt(self->lock, state);
            if (done) break;
            if (!active) { request->result = ENXIO; break; }
            int wake = self->gate->commandSleep(&self->mailbox, deadline, THREAD_UNINT);
            if (wake != THREAD_AWAKENED) {
                // An ACK may have completed just as commandSleep timed out.
                state = IOSimpleLockLockDisableInterrupt(self->lock);
                done = self->mailbox.consume(ticket, request->result, request->response);
                if (!done) self->mailbox.abandon(ticket);
                IOSimpleLockUnlockEnableInterrupt(self->lock, state);
                if (!done) request->result = ETIMEDOUT;
                break;
            }
        }
        --self->waiters;
        self->gate->commandWakeup(&self->mailbox);
        return kIOReturnSuccess;
    }
    static IOReturn replyGated(OSObject *, void *argument, void *, void *, void *) {
        auto reply = static_cast<Reply *>(argument); auto self = reply->bridge;
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(self->lock);
        reply->accepted = self->mailbox.complete(reply->epoch, reply->sequence,
            reply->opcode, reply->group, reply->status, reply->payload, reply->bytes);
        IOSimpleLockUnlockEnableInterrupt(self->lock, state);
        if (reply->accepted) self->gate->commandWakeup(&self->mailbox);
        return kIOReturnSuccess;
    }
    static IOReturn shutdownGated(OSObject *, void *argument, void *, void *, void *) {
        auto self = static_cast<BE201AirportCommandBridge *>(argument);
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(self->lock);
        self->mailbox.verifiedShutdown();
        IOSimpleLockUnlockEnableInterrupt(self->lock, state);
        self->gate->commandWakeup(&self->mailbox);
        return kIOReturnSuccess;
    }
public:
    bool bind(IOCommandGate *commandGate) {
        if (gate || !commandGate) return false;
        lock = IOSimpleLockAlloc(); if (!lock) return false;
        gate = commandGate; return true;
    }
    void ready() {
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        mailbox.start(); IOSimpleLockUnlockEnableInterrupt(lock, state);
    }
    static int exchange(void *owner, uint8_t opcode, uint8_t group, const void *payload, unsigned bytes) {
        auto self = static_cast<BE201AirportCommandBridge *>(owner);
        if (!self || !self->gate || !self->lock) return ENXIO;
        Request request{self, opcode, group, payload, bytes, ENXIO, nullptr};
        return self->gate->runAction(exchangeGated, &request) == kIOReturnSuccess ? request.result : ENXIO;
    }
    int exchangeReply(uint8_t opcode, uint8_t group, const void *payload, unsigned bytes,
                      BE201CommandMailbox::Response &response) {
        be201_airport::wipe(&response, sizeof(response));
        if (!gate || !lock) return ENXIO;
        Request request{this, opcode, group, payload, bytes, ENXIO, &response};
        return gate->runAction(exchangeGated, &request) == kIOReturnSuccess ? request.result : ENXIO;
    }
    bool take(unsigned sequence, BE201CommandMailbox::Command &command) {
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        bool result = mailbox.take(sequence, command);
        IOSimpleLockUnlockEnableInterrupt(lock, state); return result;
    }
    bool complete(uint64_t epoch, unsigned sequence, uint8_t opcode, uint8_t group, int status, const void *payload = nullptr, unsigned bytes = 0) {
        Reply reply{this, epoch, sequence, opcode, group, status, false, payload, bytes};
        return gate->runAction(replyGated, &reply) == kIOReturnSuccess && reply.accepted;
    }
    void stopAccepting() {
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        mailbox.stop(); IOSimpleLockUnlockEnableInterrupt(lock, state);
    }
    void verifiedShutdown() { gate->runAction(shutdownGated, this); }
    // Return false rather than freeing state still needed by an outstanding caller.
    // Called on the gate only after the native worker has joined.
    bool unbind() {
        if (waiters || mailbox.currentState() != BE201CommandMailbox::Idle) return false;
        if (lock) IOSimpleLockFree(lock);
        lock = nullptr; gate = nullptr; return true;
    }
};
