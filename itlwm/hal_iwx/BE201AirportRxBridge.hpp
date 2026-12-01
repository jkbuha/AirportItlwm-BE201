// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeRxAdapter.hpp"

// The native worker must call receive before returning the RBD to firmware.
// The caller owns controller/gate/ic and must cancel the worker before unbind.
// This adapter deliberately delegates replay, EAPOL and BSS handling to net80211.
class BE201AirportRxBridge {
    IOEthernetController *controller = nullptr;
    IOCommandGate *gate = nullptr;
    ieee80211com *ic = nullptr;
    unsigned accepted = 0, rejected = 0;
    struct Delivery {
        BE201AirportRxBridge *bridge;
        const unsigned char *record;
        unsigned bytes;
        ieee80211_rxinfo info;
        bool accepted;
    };
    static IOReturn receiveGated(OSObject *, void *argument, void *, void *, void *) {
        auto delivery = static_cast<Delivery *>(argument);
        auto bridge = delivery->bridge;
        if (!bridge->controller || !bridge->ic) return kIOReturnNotReady;
        mbuf_list frames;
        ml_init(&frames);
        delivery->accepted = be201ReceiveIntoNet80211(bridge->controller,
            bridge->ic, delivery->record, delivery->bytes, delivery->info, &frames);
        if_input(&bridge->ic->ic_ac.ac_if, &frames);
        if (delivery->accepted) ++bridge->accepted;
        else ++bridge->rejected;
        return kIOReturnSuccess;
    }
public:
    bool bind(IOEthernetController *owner, IOCommandGate *commandGate, ieee80211com *com) {
        if (!owner || !commandGate || !com || controller) return false;
        controller = owner; gate = commandGate; ic = com;
        accepted = rejected = 0;
        return true;
    }
    bool receive(const unsigned char *record, unsigned bytes, ieee80211_rxinfo info) {
        if (!gate || !record) return false;
        // runAction is synchronous: both the stack Delivery and DMA record stay
        // alive until the adapter has made its own mbuf copy.
        Delivery delivery{this, record, bytes, info, false};
        return gate->runAction(receiveGated, &delivery) == kIOReturnSuccess && delivery.accepted;
    }
    void unbind() { controller = nullptr; gate = nullptr; ic = nullptr; }
    unsigned acceptedFrames() const { return accepted; }
    unsigned rejectedFrames() const { return rejected; }
};
