// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <HAL/ItlHalService.hpp>

// Native CNVio3 backend. Implementation is compiled in the existing Iwx target
// translation unit so all Ventura/private net80211 build settings remain shared.
class ItlBE201 : public ItlHalService, public ItlDriverInfo, public ItlDriverController {
    OSDeclareDefaultStructors(ItlBE201)
    struct State;
    State *state = nullptr;
    ieee80211com com{};
    static int newState(ieee80211com *, ieee80211_state, int);
    static int setKey(ieee80211com *, ieee80211_node *, ieee80211_key *);
    static void deleteKey(ieee80211com *, ieee80211_node *, ieee80211_key *);
    static int sendEapol(ieee80211com *, mbuf_t);
    static void startOutput(struct _ifnet *);
    static void watchdog(struct _ifnet *);
    static int ioctl(struct _ifnet *, u_long, caddr_t);
    static int backgroundScan(ieee80211com *);
public:
    static bool match(IOPCIDevice *);
    bool attach(IOPCIDevice *) override;
    IOReturn startDeferredFirmware();
    IOReturn setReceiveBatchLimit(unsigned);
    IOReturn setTransmitTest(unsigned);
    IOReturn setReceiveAggregation(bool);
    IOReturn setHTMode(bool);
    IOReturn setWidthMode(bool enabled);
    IOReturn setFirmwareReorder(bool enabled);
    IOReturn setLinkLegacyTrial(bool enabled);
    IOReturn setScanSurvey(unsigned value);
    IOReturn confirmHTMode();
    unsigned getDataRateHalfMbps();
    void detach(IOPCIDevice *) override;
    IOReturn enable(IONetworkInterface *) override;
    IOReturn disable(IONetworkInterface *) override;
    ieee80211com *get80211Controller() override { return &com; }
    ItlDriverInfo *getDriverInfo() override { return this; }
    ItlDriverController *getDriverController() override { return this; }
    void free() override;
    const char *getFirmwareVersion() override { return "106.c88d33af.0 native CNVio3"; }
    const char *getFirmwareName() override { return "iwlwifi-bz-b0-fm-c0-c106.ucode"; }
    int16_t getBSSNoise() override { return 96; }
    bool is5GBandSupport() override { return true; }
    int getTxNSS() override;
    UInt32 supportedFeatures() override;
    const char *getFirmwareCountryCode() override { return "ZZ"; }
    uint32_t getTxQueueSize() override { return 64; }
    void clearScanningFlags() override;
    int restartScanForJoin() override;
    IOReturn setMulticastList(IOEthernetAddress *, int) override { return kIOReturnSuccess; }
};
