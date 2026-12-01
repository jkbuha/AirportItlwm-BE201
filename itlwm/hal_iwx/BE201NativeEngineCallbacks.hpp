// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201CommandMailbox.hpp"
#include "BE201NativeTx.hpp"
class BE201NativeEngineCallbacks {
public:
    struct Queues { uint64_t managementBC, managementTFD, dataBC, dataTFD; };
    enum Outcome { SafeFailure, Stopped, Unsafe };
    virtual bool stopping() = 0;
    // Immutable value snapshot prepared before worker.start(). False means
    // initial discovery must use the factory address. Never retain out.
    virtual bool copyRequestedMac(uint8_t out[6]) { (void)out; return false; }
    // Value copies only; the callback may not retain NVM/RX/DMA pointers.
    virtual void regulatory(const uint8_t *,unsigned,unsigned){}
    virtual void ready(const uint8_t mac[6], const uint8_t *nvm, unsigned bytes, Queues queues) = 0;
    virtual void receive(const uint8_t *record, unsigned bytes) = 0;
    virtual void flushReceive() = 0;
    virtual void scanComplete() = 0;
    virtual void scanCompleteStatus(const uint8_t *,unsigned){scanComplete();}
    virtual bool takeCommand(unsigned sequence, BE201CommandMailbox::Command &command) = 0;
    virtual bool commandReply(uint64_t epoch, unsigned sequence, uint8_t opcode,
        uint8_t group, int result, const uint8_t *payload, unsigned bytes) = 0;
    virtual void receiveRelease(unsigned,const uint8_t*,unsigned){}
    virtual void controlTransmitted(unsigned status) { (void)status; }
    virtual unsigned transmitWindow(){return 32;}
    virtual bool takeFrame(bool management, be201_airport::TxQueue::Frame &frame) = 0;
    virtual void transmitted(bool management, unsigned count, unsigned status, unsigned retries, unsigned rate) = 0;
    virtual void stopped(bool safe) = 0;
};
