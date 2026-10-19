// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeCommands.hpp"

// Serialized by the HAL's lock. A timed-out sent command remains reserved until
// its reply arrives or verified firmware shutdown ends this epoch. Otherwise a
// late reply could acknowledge a different key and live DMA could be overwritten.
class BE201CommandMailbox {
public:
    enum State { Idle, Queued, Sent, Completed, Abandoned };
    struct Ticket { uint64_t epoch, serial; };
    static constexpr unsigned MaxCommandBytes = 2048, MaxReplyBytes = 512;
    struct Command { Ticket ticket; uint8_t opcode, group; unsigned bytes; uint8_t payload[MaxCommandBytes]; };
    struct Response { unsigned bytes; uint8_t payload[MaxReplyBytes]; };
private:
    Command command{};
    Response response{};
    State state = Idle;
    uint64_t epoch = 1, serial = 0;
    unsigned sequence = 0;
    int result = 0;
    bool accepting = false;
    bool same(Ticket ticket) const { return ticket.epoch == command.ticket.epoch && ticket.serial == command.ticket.serial; }
    void clear() { be201_airport::wipe(&command, sizeof(command)); be201_airport::wipe(&response, sizeof(response)); state = Idle; sequence = 0; result = 0; }
public:
    ~BE201CommandMailbox() { clear(); }
    void start() { if (state == Idle) accepting = true; }
    bool enqueue(uint8_t opcode, uint8_t group, const void *payload, unsigned bytes, Ticket &ticket) {
        if (!accepting || state != Idle || (bytes && !payload) || bytes > sizeof(command.payload) || !group) return false;
        if (++serial == 0) { accepting = false; return false; }
        command.ticket = {epoch, serial}; command.opcode = opcode; command.group = group;
        command.bytes = bytes; if (bytes) memcpy(command.payload, payload, bytes); state = Queued;
        ticket = command.ticket; return true;
    }
    bool take(unsigned firmwareSequence, Command &output) {
        if (state != Queued || firmwareSequence > 65535) return false;
        output = command; sequence = firmwareSequence; state = Sent;
        be201_airport::wipe(command.payload, sizeof(command.payload));
        return true;
    }
    bool complete(uint64_t replyEpoch, unsigned firmwareSequence, uint8_t opcode, uint8_t group, int status, const void *payload = nullptr, unsigned bytes = 0) {
        if ((state != Sent && state != Abandoned) || replyEpoch != epoch ||
            sequence != firmwareSequence || command.opcode != opcode || command.group != group) return false;
        if (state == Abandoned) { clear(); return true; }
        if (bytes > sizeof(response.payload) || (bytes && !payload)) return false;
        response.bytes = bytes; if (bytes) memcpy(response.payload, payload, bytes);
        result = status; state = Completed; return true;
    }
    bool consume(Ticket ticket, int &status, Response *output = nullptr) {
        if (!same(ticket) || state != Completed) return false;
        status = result; if (output) *output = response; clear(); return true;
    }
    void abandon(Ticket ticket) {
        if (!same(ticket)) return;
        if (state == Queued || state == Completed) clear();
        else if (state == Sent) state = Abandoned;
    }
    void stop() { accepting = false; }
    // This is a capability boundary: only the worker that verified native reset
    // and bus-master shutdown may invoke it. A request to stop is insufficient.
    void verifiedShutdown() {
        accepting = false; clear(); if (++epoch == 0) ++epoch;
    }
    bool active(Ticket ticket) const { return same(ticket) && (state == Queued || state == Sent); }
    State currentState() const { return state; }
    bool isAccepting() const { return accepting; }
    uint64_t currentEpoch() const { return epoch; }
};
