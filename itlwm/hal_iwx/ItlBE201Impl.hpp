// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "ItlBE201.hpp"
#include "BE201KeyState.hpp"
#include "BE201RxAudit.hpp"
#include "BE201TxAudit.hpp"
#include "BE201NormalQoS.hpp"
#include "BE201RxBA.hpp"
#include "BE201LegacyRate.hpp"
#include "BE201ScanFrame.hpp"
#include "BE201ScanSurvey.hpp"
#include "BE201ScanTraffic.hpp"
#include "BE201ScanEbs.hpp"
#include "BE201BootMac.hpp"
#include <IOKit/IOTimerEventSource.h>
#include <libkern/zlib.h>
#include "be201_native/firmware106.inc"

OSDefineMetaClassAndStructors(ItlBE201, ItlHalService)

struct ItlBE201::State : BE201NativeEngineCallbacks {
    ItlBE201 *hal;
    IOPCIDevice *pci=nullptr;
    BE201AirportWorker worker;
    BE201AirportCommandBridge commands;
    BE201AirportKeyAdapter keys;
    BE201KeyState keyState;
    be201_airport::BeaconRateCache beaconRates;
    BE201ScanSurvey survey{};uint64_t surveyDeadline=0;
    IOSimpleLock *txLock=nullptr;
    be201_airport::TxQueue management, data;
    BE201TxAudit txAudit{};uint64_t txAuditEpoch=0;
    be201_airport::TxQueue::Frame frameWorkspace{};
    uint8_t validationWorkspace[2368]{};
    uint8_t nvm[488]{};
    be201::ScanRegulatory scanRegulatory;be201::ScanMccHint regulatoryHint;
    unsigned scanActiveChannels=0,regulatoryEvents=0,regulatoryVersion=0,regulatoryIgnored=0,regulatoryWorldUpgrades=0;
    unsigned regulatoryRefreshes=0,regulatoryRefreshFailures=0,regulatoryStale=0;
    uint64_t regulatoryEpoch=1,regulatoryAttemptEpoch=0;bool regulatoryRefreshing=false,regulatoryLarSupported=false;
    Queues queues{};
    IOTimerEventSource *transitionTimer=nullptr;
    int (*stackNewState)(ieee80211com *,ieee80211_state,int)=nullptr;
    ieee80211_state desired=IEEE80211_S_INIT,executingState=IEEE80211_S_INIT;
    int executingArgument=-1;
    int desiredArgument=-1;
    bool readyFlag=false, attached=false, scanning=false, transitioning=false, closing=false, receiving=false;
    bool pendingTransition=false, pendingBackground=false;
    unsigned pendingKeyDelete=0;
    // Value-owned keys only: never retain a net80211 node/key pointer across
    // commandSleep. EBUSY promises asynchronous completion to the supplicant.
    ieee80211_key pendingKeys[5]{};
    uint64_t pendingKeyGenerations[5]{};
    uint8_t pendingKeyPeers[5][6]{};
    unsigned pendingKeyInstall=0,keyDeferrals=0,keyDeferredFailures=0;
    ieee80211_key installingKey{};unsigned installingSlot=5;

    uint64_t transitionGeneration=0;
    uint64_t executingGeneration=0;
    be201_airport::ProgrammedPhy programmedPhy{};
    bool managementAdded=false, dataAdded=false, associated=false, authorized=false, contextDirty=false;
    bool workerBound=false, deferred=false, manualStartAllowed=false, preparingScan=false;
    uint8_t requestedBootMac[6]{};
    bool requestedBootMacValid=false;
    unsigned rxProtected=0,rxProtectedAccepted=0,rxRejected=0,rxDelivered=0,txProtected=0;
    unsigned rxFrames=0,txFrames=0,txReclaimed=0,txFailures=0,commandReplies=0;
    mbuf_list rxBatch{};
    unsigned rxBatchLimit=32,rxBatchFlushes=0,rxBatchPeak=0,enableCalls=0,disableCalls=0;
    // The generic stack uses QoS framing only after TX-BA; this native path
    // uses normal-ACK TID0 QoS with HT even though TX aggregation is disabled.
    unsigned txNormalQoS=0,txWindow=32;bool htNormalQoS=true;
    bool rxBAEnabled=true;unsigned rxBAStart=0,rxBAStop=0,rxBAIds[16]{};
    ieee80211_node *rxBANodes[16]{};uint64_t rxBAGenerations[16]{};
    unsigned rxBARequests=0,rxBAAccepted=0,rxBAErrors=0,rxBAReleases=0,rxBADropped=0;
    unsigned scanRequests=0,associatedScanRequests=0,scanCompletions=0,scanFailures=0;
    unsigned joinChannelScans=0; // 2026-12-01: single-channel WCL join scans
    unsigned directedScans=0,directedScanChannels=0,directedCacheBypass=0; // 2026-12-03: named-SSID WCL scans (Instant Hotspot)
    unsigned wclReadyEvents=0; // 2026-12-04: DRIVER_READY reported to WCL after enable
    unsigned directedEbsSkipped=0,directedRestricted=0,directedRestrictedChannels=0; // 2026-12-04 v5f
    unsigned joinScanAborts=0,joinScanAbortFailures=0;int joinScanAbortLast=0;
    // 2026-12-05 v5g: country kept across firmware reloads (resume, WCL MAC restart) and applied before
    // association, so the first scans can probe; stuck-scan watchdog for lost SCAN_COMPLETE.
    be201::ScanMccHint rememberedCountry{};unsigned earlyRegulatoryTries=0;
    unsigned regulatoryEarlyRefreshes=0,regulatoryCountryCarried=0,scanWatchdogs=0,scanWatchdogAbortFailures=0;
    uint64_t scanStartedNs=0;
    unsigned apDisconnects=0,lastAPDisconnectReason=0,foreignScanFrames=0;
    bool scanAssociated=false;
    uint64_t lastScanCompletedNs=0;
    unsigned cacheScanRequests=0,roamScanRequests=0,cacheScanReused=0;
    be201_airport::ScanTraffic scanTraffic{};
    unsigned trafficScanDeferred=0;
    unsigned fragmentedScanRequests=0;
    bool scanFragmented=false;
    be201_airport::ScanEbsPolicy scanEbsPolicy{};
    bool scanEbs=false,scanSuccessful=true;
    unsigned scanEbsRequests=0,scanEbsFallbacks=0,scanForeignCompletions=0,lastScanStatus=0,lastScanEbsStatus=3;
    unsigned localDeauths=0,localDisassocs=0,lastLocalDisconnectReason=0;
    unsigned foreignLinkFrames=0;

    unsigned lastDataRate=0,lastTxNSS=1;
    bool macPowerApplied=false;unsigned macPowerUpdates=0,macPowerFailures=0,macPowerStale=0,macKeepAlive=0;int macPowerLastResult=0;
    unsigned rxBAPreAdvances=0;
    unsigned rxBAOldDrops=0,rxBADuplicateDrops=0,rxBAFirmwareDuplicateHints=0,rxBAFirmwareHintPasses=0,rxBAFirmwareHintSamples=0,rxBAAMSDUDrops=0,rxBAMatched=0;
    unsigned rxDataRate=0,rxDataHT=0,rxDataOther=0,rxMCS[16]{};uint64_t rxDataBytes=0;
    be201_airport::HtRxCounts rxHTCounts{};unsigned tlcFlags=0;
    unsigned rxDropSamples=0,eapolPeerQueued=0,eapolPeerCompleted=0,eapolPeerFailed=0,eapolFallbackQueued=0;
    unsigned auditUnicast=0,auditGroup=0,auditQoS=0,auditPad=0,auditAMSDU=0;
    unsigned auditCurrentIV=0,auditAlternateIV=0,auditNeitherIV=0,auditNoEthernet=0;
    unsigned auditLegacySamples=0,auditHTSamples=0;
    unsigned lastTxStatus=0,lastTxRetries=0,lastTxRate=0,authResponses=0,assocResponses=0,eapolRx=0,eapolTx=0,keyInstalls=0;
    int failure=0;
    unsigned chains=0,rxChains=0;
    be201_airport::WidthTrialPeer widthPeer{};
    bool firmwareReorder=false;uint64_t reorderTrialDeadline=0;
    bool vhtRequested=false,vhtPeerEligible=false;uint8_t vhtRejectedPeer[6]{};
    unsigned rxVHT=0,rxVHTWidth[3]{},rxVHTMCS[8]{},rxVHTNSS[2]{},rxVHTGI[2]{};
    bool htEnabled=true,width40Enabled=false;unsigned nvm40Channels=0;uint64_t htTrialDeadline=0;
    be201_airport::Bss bss{};
    be201_airport::LinkParameters appliedLink{},attemptedLink{};
    bool linkAppliedValid=false,linkAttemptValid=false,linkLegacyTrial=false,pendingLinkParameters=false;
    uint64_t linkTrialDeadline=0;
    unsigned linkUpdates=0,linkFailures=0,linkStaleCompletions=0;
    int linkLastResult=0;
    explicit State(ItlBE201 *owner):hal(owner){ml_init(&rxBatch);}
    IOCommandGate *gate(){return hal->getMainCommandGate();}
    ieee80211com *ic(){return &hal->com;}
    void releaseWidthPeer(){
        bool pinned=bool(ic()->ic_flags&IEEE80211_F_DESBSSID);
        if(widthPeer.release(pinned,ic()->ic_des_bssid)){
            if(pinned)ic()->ic_flags|=IEEE80211_F_DESBSSID;
            else ic()->ic_flags&=~IEEE80211_F_DESBSSID;
        }
    }
    void configureChannels(){
        unsigned low=0,high=0;nvm40Channels=0;
        for(unsigned ch=1;ch<=IEEE80211_CHAN_MAX;++ch){
            auto &channel=ic()->ic_channels[ch];
            unsigned profile=be201_airport::nvmLegacyProfile(nvm,sizeof(nvm),ch);
            channel.ic_freq=0;channel.ic_flags=0;
            if(!(profile&1))continue;
            const bool band5=ch>14;
            channel.ic_freq=ieee80211_ieee2mhz(ch,band5?IEEE80211_CHAN_5GHZ:IEEE80211_CHAN_2GHZ);
            channel.ic_flags=band5?IEEE80211_CHAN_5GHZ|IEEE80211_CHAN_OFDM|IEEE80211_CHAN_PASSIVE:
                IEEE80211_CHAN_2GHZ|IEEE80211_CHAN_CCK|IEEE80211_CHAN_OFDM|IEEE80211_CHAN_DYN;
            if(htEnabled)channel.ic_flags|=IEEE80211_CHAN_HT20;
            unsigned offset=be201_airport::nvm40Offset(nvm,sizeof(nvm),ch);
            if(offset){++nvm40Channels;if(htEnabled && width40Enabled)
                channel.ic_flags|=offset==1?IEEE80211_CHAN_HT40U:IEEE80211_CHAN_HT40D;}

            if(htEnabled && vhtRequested && band5 && be201_airport::nvmVht(nvm,sizeof nvm)){
                channel.ic_flags|=IEEE80211_CHAN_VHT20;
                if(vhtPeerEligible && scanRegulatory.permits80({nvm,sizeof nvm},ch)){
                    channel.ic_flags|=IEEE80211_CHAN_VHT80;
                    if(offset)channel.ic_flags|=offset==1?(IEEE80211_CHAN_HT40U|IEEE80211_CHAN_VHT40U):(IEEE80211_CHAN_HT40D|IEEE80211_CHAN_VHT40D);
                }
            }
            if(!(profile&8))channel.ic_flags|=IEEE80211_CHAN_PASSIVE;
            if(profile&16)channel.ic_flags|=IEEE80211_CHAN_DFS;
            if(band5)++high;else ++low;
        }
        // Linux's FM RF configuration (BE201) supports LDPC in HT. The shared
        // net80211 parser intersects the AP's LDPC bit with this local flag.
        ic()->ic_htcaps=IEEE80211_HTCAP_LDPC|IEEE80211_HTCAP_SGI20|(IEEE80211_HTCAP_SMPS_DIS<<IEEE80211_HTCAP_SMPS_SHIFT);
        if(htEnabled && (width40Enabled || vhtPeerEligible) && nvm40Channels)ic()->ic_htcaps|=IEEE80211_HTCAP_CBW20_40|IEEE80211_HTCAP_SGI40;
        memset(ic()->ic_sup_mcs,0,sizeof(ic()->ic_sup_mcs));
        if(rxChains)ic()->ic_sup_mcs[0]=255;if(rxChains==3)ic()->ic_sup_mcs[1]=255;
        ic()->ic_max_rxrate=(htEnabled && width40Enabled && nvm40Channels)?(rxChains==3?300:150):(rxChains==3?144:72);
        ic()->ic_ampdu_params=rxBAEnabled?(IEEE80211_AMPDU_PARAM_SS_4|3):0;
        if(htEnabled)ic()->ic_flags|=IEEE80211_F_HTON|IEEE80211_F_QOS;else ic()->ic_flags&=~(IEEE80211_F_HTON|IEEE80211_F_QOS);
        ic()->ic_flags&=~IEEE80211_F_VHTON;
        ic()->ic_vhtcaps=0;ic()->ic_vht_rx_mcs_map=ic()->ic_vht_tx_mcs_map=htole16(0xffff);
        ic()->ic_vht_rx_highest=ic()->ic_vht_tx_highest=0;
        memset(ic()->ic_vht_sup_mcs,0,sizeof(ic()->ic_vht_sup_mcs));
        if(htEnabled && vhtRequested && be201_airport::nvmVht(nvm,sizeof nvm)){
            // Conservative native capabilities. MPDU3895/A-MPDU64KiB, no
            // STBC/beamforming/160MHz/extended NSS/HE/EHT capabilities.
            ic()->ic_vhtcaps=IEEE80211_VHTCAP_RXLDPC|IEEE80211_VHTCAP_SHORT_GI_80|(3U<<23);
            ic()->ic_vht_rx_mcs_map=htole16(be201_airport::vhtMcsMap(rxChains==3?2:1));
            ic()->ic_vht_tx_mcs_map=htole16(be201_airport::vhtMcsMap(chains==3?2:1));
            ic()->ic_vht_sup_mcs[0]=255;if(rxChains==3)ic()->ic_vht_sup_mcs[1]=255;
            if(vhtPeerEligible)ic()->ic_flags|=IEEE80211_F_VHTON;
        }
        ic()->ic_modecaps=0;
        ieee80211_channel_init(&ic()->ic_ac.ac_if);
        hal->getController()->setProperty("BE201ChannelCount2GHz",low,32);
        hal->getController()->setProperty("BE201ChannelCount5GHz",high,32);
        hal->getController()->setProperty("BE201NVMChannelCount",be201_airport::nvm32(nvm+24),32);
        BE201Log::append("BE201-AIRPORT NVM channels low=%u high=%u profiles=%u sku=0x%x\n",low,high,
            be201_airport::nvm32(nvm+24),be201_airport::nvm32(nvm+8));
    }
    int boot(){
        // All callers hold the HAL gate. A failed start must not overwrite
        // the address snapshot still being read by an existing worker.
        if(worker.isRunning() || worker.isBlocked())return EBUSY;
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
        requestedBootMacValid=be201::BootMac::valid(ic()->ic_myaddr);
        if(requestedBootMacValid)memcpy(requestedBootMac,ic()->ic_myaddr,6);
#endif
        scanRegulatory.reset();regulatoryHint.reset();regulatoryVersion=0;regulatoryLarSupported=false;++regulatoryEpoch;regulatoryAttemptEpoch=0;scanActiveChannels=0;
        earlyRegulatoryTries=0;scanStartedNs=0;
        if(rememberedCountry.valid){regulatoryHint=rememberedCountry;++regulatoryCountryCarried;}
        tlcFlags=0;macPowerApplied=false;macKeepAlive=0;macPowerLastResult=0;
        clearRxBA();readyFlag=false;failure=0;closing=false;scanning=false;
        linkAppliedValid=linkAttemptValid=pendingLinkParameters=false;
        linkLegacyTrial=false;linkTrialDeadline=0;linkLastResult=0;
        programmedPhy={};managementAdded=dataAdded=associated=authorized=contextDirty=false;
        keyState.reset();clearPendingKeys();pendingKeyDelete=0;
        txAudit={};++txAuditEpoch;
        if(!worker.start())return EIO;
        AbsoluteTime deadline;clock_interval_to_deadline(18,kSecondScale,reinterpret_cast<uint64_t*>(&deadline));
        while(!readyFlag && !failure){int wake=gate()->commandSleep(&readyFlag,deadline,THREAD_UNINT);
            if(wake!=THREAD_AWAKENED && !readyFlag)return ETIMEDOUT;}
        return readyFlag?0:EIO;
    }
    void publish(){
        auto controller=hal->getController();controller->setProperty("BE201IntegrationVersion","native-airport-stage99");
        controller->setProperty("BE201VHT80Requested",vhtRequested);
        controller->setProperty("BE201VHTPeerEligible",vhtPeerEligible);
        controller->setProperty("BE201VHTNegotiated",associated && bss.vht.enabled);
        controller->setProperty("BE201RegulatoryCapabilities",scanRegulatory.cap,32);
        controller->setProperty("BE201RXVHTFrames",rxVHT,32);
        for(unsigned i=0;i<3;++i){char name[40];snprintf(name,sizeof name,"BE201RXVHT%uFrames",20U<<i);controller->setProperty(name,rxVHTWidth[i],32);}
        for(unsigned i=0;i<8;++i){char name[40];snprintf(name,sizeof name,"BE201RXVHTMCS%u",i);controller->setProperty(name,rxVHTMCS[i],32);}
        controller->setProperty("BE201RXVHT1SSFrames",rxVHTNSS[0],32);controller->setProperty("BE201RXVHT2SSFrames",rxVHTNSS[1],32);
        controller->setProperty("BE201RXVHTLGIFrames",rxVHTGI[0],32);controller->setProperty("BE201RXVHTSGIFrames",rxVHTGI[1],32);
        controller->setProperty("BE201LDPCAdvertised",htEnabled && bool(ic()->ic_htcaps&IEEE80211_HTCAP_LDPC));
        controller->setProperty("BE201LDPCNegotiated",associated && bss.ht.enabled && (bss.vht.enabled?bss.vht.ldpc:bss.ht.ldpc));
        controller->setProperty("BE201TLCFlags",tlcFlags,32);
        controller->setProperty("BE201ScanActiveChannels",scanActiveChannels,32);
        controller->setProperty("BE201RegulatoryValid",scanRegulatory.valid);
        controller->setProperty("BE201RegulatoryLARSupported",regulatoryLarSupported);
        controller->setProperty("BE201RegulatoryLAREnabled",be201::nvmLarEnabled({nvm,sizeof nvm},regulatoryLarSupported));
        controller->setProperty("BE201RegulatoryActiveHighChannels",scanRegulatory.activeCount({nvm,sizeof nvm},regulatoryLarSupported,true),32);
        controller->setProperty("BE201RegulatoryChannelCount",scanRegulatory.count,32);
        controller->setProperty("BE201RegulatoryActiveChannels",scanRegulatory.activeCount({nvm,sizeof nvm},regulatoryLarSupported),32);
        controller->setProperty("BE201RegulatoryEvents",regulatoryEvents,32);
        controller->setProperty("BE201RegulatoryIgnoredWifiHints",regulatoryIgnored,32);
        controller->setProperty("BE201RegulatoryWorldUpgrades",regulatoryWorldUpgrades,32);
        controller->setProperty("BE201RegulatoryRefreshes",regulatoryRefreshes,32);
        controller->setProperty("BE201RegulatoryRefreshFailures",regulatoryRefreshFailures,32);
        controller->setProperty("BE201RegulatoryStaleReplies",regulatoryStale,32);
        char country[3]={char(scanRegulatory.mcc>>8),char(scanRegulatory.mcc),0};
        controller->setProperty("BE201RegulatoryCountry",scanRegulatory.valid?country:"unknown");
        controller->setProperty("BE201MacPowerApplied",macPowerApplied && readyFlag && associated && authorized);
        controller->setProperty("BE201MacPowerKeepAliveSeconds",macKeepAlive,32);
        controller->setProperty("BE201MacPowerFlags",static_cast<uint64_t>(0),32);
        controller->setProperty("BE201MacPowerUpdates",macPowerUpdates,32);
        controller->setProperty("BE201MacPowerFailures",macPowerFailures,32);
        controller->setProperty("BE201MacPowerStaleCompletions",macPowerStale,32);
        controller->setProperty("BE201MacPowerLastResult",macPowerLastResult,32);
        controller->setProperty("BE201RXHTLDPCFrames",rxHTCounts.coding[1],32);
        controller->setProperty("BE201RXHTBCCFrames",rxHTCounts.coding[0],32);
        controller->setProperty("BE201RXHTSGIFrames",rxHTCounts.gi[1],32);
        controller->setProperty("BE201RXHTLGIFrames",rxHTCounts.gi[0],32);
        controller->setProperty("BE201RXHT20Frames",rxHTCounts.width[0],32);
        controller->setProperty("BE201RXHT40Frames",rxHTCounts.width[1],32);
        controller->setProperty("BE201LinkLegacyTrial",linkLegacyTrial);
        controller->setProperty("BE201LinkParametersApplied",linkAppliedValid);
        controller->setProperty("BE201LinkAppliedLegacy",linkAppliedValid && appliedLink.legacy);
        controller->setProperty("BE201LinkSourceValid",linkAppliedValid && appliedLink.sourceValid);
        controller->setProperty("BE201LinkQoSFlags",linkAppliedValid?appliedLink.qosFlags(bss.ht.enabled):0,32);
        controller->setProperty("BE201LinkProtectionFlags",linkAppliedValid?appliedLink.protection:0,32);
        controller->setProperty("BE201LinkParameterUpdates",linkUpdates,32);
        controller->setProperty("BE201LinkParameterFailures",linkFailures,32);
        controller->setProperty("BE201LinkStaleCompletions",linkStaleCompletions,32);
        controller->setProperty("BE201LinkLastResult",unsigned(linkLastResult),32);
        if(linkAppliedValid)for(unsigned i=0;i<4;++i){
            const char *keys[]={"BE201LinkBEAifsn","BE201LinkBKAifsn","BE201LinkVIAifsn","BE201LinkVOAifsn"};
            controller->setProperty(keys[i],appliedLink.ac[i].aifsn,32);
        }
        controller->setProperty("BE201Ready",readyFlag);controller->setProperty("BE201FirmwareDeferred",deferred && !manualStartAllowed);controller->setProperty("BE201Associated",associated);
        controller->setProperty("BE201Authorized",authorized);controller->setProperty("BE201Scanning",scanning);
        controller->setProperty("BE201ScanRequests",scanRequests,32);
        controller->setProperty("BE201JoinChannelScans",joinChannelScans,32);
        controller->setProperty("BE201DirectedScans",directedScans,32);controller->setProperty("BE201DirectedScanChannels",directedScanChannels,32);controller->setProperty("BE201DirectedCacheBypass",directedCacheBypass,32);controller->setProperty("BE201WCLReadyEvents",wclReadyEvents,32);controller->setProperty("BE201DirectedEbsSkipped",directedEbsSkipped,32);controller->setProperty("BE201DirectedRestricted",directedRestricted,32);controller->setProperty("BE201DirectedRestrictedChannels",directedRestrictedChannels,32);controller->setProperty("BE201ProbeResponses",ic()->ic_probe_resp_rx,32);controller->setProperty("BE201HiddenSsidFills",ic()->ic_hidden_ssid_fills,32);
        controller->setProperty("BE201JoinScanAborts",joinScanAborts,32);
        controller->setProperty("BE201JoinScanAbortFailures",joinScanAbortFailures,32);
        controller->setProperty("BE201JoinScanAbortLast",uint32_t(joinScanAbortLast),32);
        controller->setProperty("BE201AssociatedScanRequests",associatedScanRequests,32);
        controller->setProperty("BE201ScanCompletions",scanCompletions,32);
        controller->setProperty("BE201ScanFailures",scanFailures,32);
        controller->setProperty("BE201RegulatoryEarlyRefreshes",regulatoryEarlyRefreshes,32);
        controller->setProperty("BE201RegulatoryCountryCarried",regulatoryCountryCarried,32);
        controller->setProperty("BE201RememberedCountry",rememberedCountry.valid?rememberedCountry.mcc:0,32);
        controller->setProperty("BE201ScanWatchdogs",scanWatchdogs,32);
        controller->setProperty("BE201ScanWatchdogAbortFailures",scanWatchdogAbortFailures,32);
        controller->setProperty("BE201ScanAssociated",scanAssociated);
        controller->setProperty("BE201CacheScanRequests",cacheScanRequests,32);
        controller->setProperty("BE201RoamScanRequests",roamScanRequests,32);
        controller->setProperty("BE201CacheScanReused",cacheScanReused,32);
        controller->setProperty("BE201TrafficScanDeferred",trafficScanDeferred,32);
        controller->setProperty("BE201FragmentedScanRequests",fragmentedScanRequests,32);
        controller->setProperty("BE201ScanFragmented",scanFragmented);
        controller->setProperty("BE201ScanEbsSupported",scanEbsPolicy.caps.supported);
        controller->setProperty("BE201ScanEbsFragSupported",scanEbsPolicy.caps.fragmented);
        controller->setProperty("BE201ScanEbsSelected",scanEbs);
        controller->setProperty("BE201ScanEbsFailed",scanEbsPolicy.failed);
        controller->setProperty("BE201ScanEbsRequests",scanEbsRequests,32);
        controller->setProperty("BE201ScanEbsFallbacks",scanEbsFallbacks,32);
        controller->setProperty("BE201ScanForeignCompletions",scanForeignCompletions,32);
        controller->setProperty("BE201LastScanStatus",lastScanStatus,32);
        controller->setProperty("BE201LastScanEbsStatus",lastScanEbsStatus,32);
        controller->setProperty("BE201LocalDeauths",localDeauths,32);
        controller->setProperty("BE201LocalDisassocs",localDisassocs,32);
        controller->setProperty("BE201LastLocalDisconnectReason",lastLocalDisconnectReason,32);
        controller->setProperty("BE201ForeignLinkFrames",foreignLinkFrames,32);
        controller->setProperty("BE201PeerRSSI",ic()->ic_bss?unsigned(ic()->ic_bss->ni_rssi):0,32);

        controller->setProperty("BE201APDisconnects",apDisconnects,32);
        controller->setProperty("BE201ForeignScanFrames",foreignScanFrames,32);
        controller->setProperty("BE201LastAPDisconnectReason",lastAPDisconnectReason,32);
        controller->setProperty("BE201LastError",failure,32);controller->setProperty("BE20180211State",ic()->ic_state,32);
        controller->setProperty("BE201RXFrames",rxFrames,32);controller->setProperty("BE201TXQueued",txFrames,32);
        controller->setProperty("BE201TXReclaimed",txReclaimed,32);controller->setProperty("BE201TXFailures",txFailures,32);
        controller->setProperty("BE201CommandReplies",commandReplies,32);
        controller->setProperty("BE201ProtectedRX",rxProtected,32);controller->setProperty("BE201ProtectedRXAccepted",rxProtectedAccepted,32);
        controller->setProperty("BE201RXRejected",rxRejected,32);controller->setProperty("BE201EthernetRX",rxDelivered,32);controller->setProperty("BE201ProtectedTX",txProtected,32);
        controller->setProperty("BE201NormalQoSTX",txNormalQoS,32);
        controller->setProperty("BE201RXBAEnabled",rxBAEnabled);
        controller->setProperty("BE201RXBARequests",rxBARequests,32);controller->setProperty("BE201RXBAAccepted",rxBAAccepted,32);
        controller->setProperty("BE201RXBAErrors",rxBAErrors,32);controller->setProperty("BE201RXBAReleases",rxBAReleases,32);
        controller->setProperty("BE201RXBADropped",rxBADropped,32);
        controller->setProperty("BE201RXBAOldSNDrops",rxBAOldDrops,32);
        controller->setProperty("BE201RXBADuplicateDrops",rxBADuplicateDrops,32);
        controller->setProperty("BE201RXBAFirmwareDuplicateHints",rxBAFirmwareDuplicateHints,32);
        controller->setProperty("BE201RXBAFirmwareHintPasses",rxBAFirmwareHintPasses,32);
        controller->setProperty("BE201RXBAUnexpectedAMSDUDrops",rxBAAMSDUDrops,32);
        controller->setProperty("BE201RXBAMatched",rxBAMatched,32);
        controller->setProperty("BE201RXDataBytes",rxDataBytes,64);
        controller->setProperty("BE201RXDataRateFlags",rxDataRate,32);
        controller->setProperty("BE201RXDataHTFrames",rxDataHT,32);
        controller->setProperty("BE201RXDataOtherRateFrames",rxDataOther,32);
        for(unsigned i=0;i<16;++i){char key[32];snprintf(key,sizeof(key),"BE201RXMCS%u",i);controller->setProperty(key,rxMCS[i],32);}
        unsigned baCount=0;for(unsigned i=0;i<16;++i)if(rxBAIds[i])++baCount;
        controller->setProperty("BE201RXBAActive",baCount,32);
        controller->setProperty("BE201RXBAGapTimeouts",ic()->ic_stats.is_ht_rx_ba_window_gap_timeout,32);
        controller->setProperty("BE201RXBAPreAdvances",rxBAPreAdvances,32);
        controller->setProperty("BE201RXBABelowWindow",ic()->ic_stats.is_ht_rx_frame_below_ba_winstart,32);
        controller->setProperty("BE201RXBAAboveWindow",ic()->ic_stats.is_ht_rx_frame_above_ba_winend,32);
        controller->setProperty("BE201RXBANoBuffer",ic()->ic_stats.is_ht_rx_ba_no_buf,32);
        controller->setProperty("BE201RXBAWindowJumps",ic()->ic_stats.is_ht_rx_ba_window_jump,32);
        controller->setProperty("BE201RXBAFrameLost",ic()->ic_stats.is_ht_rx_ba_frame_lost,32);
        controller->setProperty("BE201RXCCMPReplays",ic()->ic_stats.is_ccmp_replays,32);
        controller->setProperty("BE201RXCCMPDecryptErrors",ic()->ic_stats.is_ccmp_dec_errs,32);
        controller->setProperty("BE201TXWindow",txWindow,32);controller->setProperty("BE201HTNormalQoSEnabled",htNormalQoS);
        controller->setProperty("BE201PeerQoS",bool(ic()->ic_bss && (ic()->ic_bss->ni_flags&IEEE80211_NODE_QOS)));
        controller->setProperty("BE201HTEnabled",htEnabled);
        controller->setProperty("BE201ScanSurveyEnabled",survey.enabled);
        controller->setProperty("BE201ScanSurveyChannel",survey.channel,32);
        controller->setProperty("BE201ScanSurveyLongDwell",survey.longDwell);
        controller->setProperty("BE201ScanSurveySamples",survey.count,32);
        if(survey.enabled || survey.count){
            controller->setProperty("BE201ScanRXChannels",survey.raw,sizeof(survey.raw));
            controller->setProperty("BE201ScanValidChannels",survey.valid,sizeof(survey.valid));
            controller->setProperty("BE201ScanBeaconChannels",survey.beacons,sizeof(survey.beacons));
            controller->setProperty("BE201ScanRawSamples",survey.samples,sizeof(survey.samples));
        }
        controller->setProperty("BE201RXBadChannel",ic()->ic_stats.is_rx_badchan,32);
        controller->setProperty("BE201RXChannelMismatch",ic()->ic_stats.is_rx_chanmismatch,32);
        controller->setProperty("BE201RXShortElement",ic()->ic_stats.is_rx_elem_toosmall,32);
        controller->setProperty("BE201RXManagementDiscard",ic()->ic_stats.is_rx_mgtdiscard,32);
        controller->setProperty("BE201Width40Enabled",width40Enabled);
        controller->setProperty("BE201FirmwareReorder",firmwareReorder);
        controller->setProperty("BE201EapolPeerQueued",eapolPeerQueued,32);
        controller->setProperty("BE201EapolPeerCompleted",eapolPeerCompleted,32);
        controller->setProperty("BE201EapolPeerFailed",eapolPeerFailed,32);
        controller->setProperty("BE201EapolFallbackQueued",eapolFallbackQueued,32);
        controller->setProperty("BE201EapolControlPort",ic()->ic_send_eapol!=nullptr);
        controller->setProperty("BE201WidthTrialPeerPinned",widthPeer.active);
        controller->setProperty("BE201NVMHT40Channels",nvm40Channels,32);
        controller->setProperty("BE201NegotiatedWidthMHz",associated && bss.ht.enabled?(20U<<bss.width()):20,32);
        controller->setProperty("BE201PHYControlPosition",programmedPhy.control,32);
        controller->setProperty("BE201PHYWidthMHz",programmedPhy.added?(20U<<programmedPhy.width):0,32);
        controller->setProperty("BE201PeerHTCaps",ic()->ic_bss?ic()->ic_bss->ni_htcaps:0,32);
        controller->setProperty("BE201PeerHTOperation",ic()->ic_bss?ic()->ic_bss->ni_htop0:0,32);

        controller->setProperty("BE201HTNegotiated",bool(ic()->ic_bss && (ic()->ic_bss->ni_flags&IEEE80211_NODE_HT)));
        controller->setProperty("BE201HTMCS",ic()->ic_bss?unsigned(ic()->ic_bss->ni_txmcs):0xffffffffU,32);
        controller->setProperty("BE201HTStreams",bss.ht.mcs[1]?2:1,32);
        controller->setProperty("BE201HTTrialActive",bool(htTrialDeadline));
        controller->setProperty("BE201RXBatchLimit",rxBatchLimit,32);
        controller->setProperty("BE201RXBatchFlushes",rxBatchFlushes,32);
        controller->setProperty("BE201RXBatchPeak",rxBatchPeak,32);
        controller->setProperty("BE201EnableCalls",enableCalls,32);
        controller->setProperty("BE201DisableCalls",disableCalls,32);
        controller->setProperty("BE201InterfaceFlags",ic()->ic_ac.ac_if.if_flags,32);
        controller->setProperty("BE201RXAuditUnicast",auditUnicast,32);
        controller->setProperty("BE201RXAuditGroup",auditGroup,32);
        controller->setProperty("BE201RXAuditQoS",auditQoS,32);
        controller->setProperty("BE201RXAuditPadded",auditPad,32);
        controller->setProperty("BE201RXAuditAMSDU",auditAMSDU,32);
        controller->setProperty("BE201RXAuditCurrentIV",auditCurrentIV,32);
        controller->setProperty("BE201RXAuditAlternateIV",auditAlternateIV,32);
        controller->setProperty("BE201RXAuditNeitherIV",auditNeitherIV,32);
        controller->setProperty("BE201RXAuditNoEthernet",auditNoEthernet,32);
        auto stats=&ic()->ic_stats;
        controller->setProperty("BE201RXDuplicate",stats->is_rx_dup,32);
        controller->setProperty("BE201RXTooShort",stats->is_rx_tooshort,32);
        controller->setProperty("BE201RXNoMbuf",stats->is_rx_nombuf,32);
        controller->setProperty("BE201RXUnauthorized",stats->is_rx_unauth,32);
        controller->setProperty("BE201CCMPSoftwareMICFailure",stats->is_ccmp_dec_errs,32);
        controller->setProperty("BE201RXWrongBSS",stats->is_rx_wrongbss,32);controller->setProperty("BE201RXWrongDirection",stats->is_rx_wrongdir,32);
        controller->setProperty("BE201RXNotAssociated",stats->is_rx_notassoc,32);controller->setProperty("BE201RXNoKey",stats->is_rx_nowep,32);
        controller->setProperty("BE201RXUnencrypted",stats->is_rx_unencrypted,32);controller->setProperty("BE201RXDecryptFailure",stats->is_rx_wepfail,32);
        controller->setProperty("BE201RXDecapFailure",stats->is_rx_decap,32);controller->setProperty("BE201CCMPReplays",stats->is_ccmp_replays,32);
        controller->setProperty("BE201TxAuditVersion",1,32);
        controller->setProperty("BE201TxAuditEpoch",txAuditEpoch,64);
        controller->setProperty("BE201TxAuditSamples",txAudit.samples,32);
        controller->setProperty("BE201TxAuditSourceLocal",txAudit.sourceLocal,32);
        controller->setProperty("BE201TxAuditSourceBss",txAudit.sourceBss,32);
        controller->setProperty("BE201TxAuditReceiverPeer",txAudit.receiverPeer,32);
        controller->setProperty("BE201TxAuditLocalBss",txAudit.localBss,32);
        controller->setProperty("BE201TxAuditToDS",txAudit.toDS,32);
        controller->setProperty("BE201TxAuditQoS",txAudit.qos,32);
        controller->setProperty("BE201TxAuditProtected",txAudit.protectedFrames,32);
        controller->setProperty("BE201TxAuditInstalledKey",txAudit.installedKey,32);
        controller->setProperty("BE201TxAuditAuthorized",txAudit.authorizedFrames,32);
        controller->setProperty("BE201TxAuditNodeQoS",txAudit.nodeQoS,32);
        controller->setProperty("BE201TxAuditHT",txAudit.ht,32);
        controller->setProperty("BE201KeyDeferredVersion",1,32);
        controller->setProperty("BE201KeyEarlyRunVersion",1,32);
        controller->setProperty("BE201KeyDeferrals",keyDeferrals,32);
        controller->setProperty("BE201KeyDeferredFailures",keyDeferredFailures,32);
        controller->setProperty("BE201KeyPendingMask",pendingKeyInstall,32);
        controller->setProperty("BE201PortValid",ic()->ic_bss && ic()->ic_bss->ni_port_valid);
        controller->setProperty("BE201LastDataTXRateHalfMbps",lastDataRate,32);
        controller->setProperty("BE201LastTXStatus",lastTxStatus,32);controller->setProperty("BE201LastTXRetries",lastTxRetries,32);controller->setProperty("BE201LastTXRate",lastTxRate,32);
        controller->setProperty("BE201AuthResponses",authResponses,32);controller->setProperty("BE201AssocResponses",assocResponses,32);controller->setProperty("BE201EapolRX",eapolRx,32);controller->setProperty("BE201EapolTX",eapolTx,32);controller->setProperty("BE201KeyInstalls",keyInstalls,32);
    }
    void publishLog(){
        auto text=static_cast<char*>(IOMalloc(BE201Log::capacity+1));if(!text)return;
        BE201Log::copy(text,BE201Log::capacity+1);hal->getController()->setProperty("BE201Log",text);
        IOFree(text,BE201Log::capacity+1);
    }
    static void *allocateZ(void *,unsigned items,unsigned bytes){
        if(items && bytes>SIZE_MAX/items)return nullptr;
        size_t n=size_t(items)*bytes;if(n>SIZE_MAX-sizeof(size_t))return nullptr;
        auto p=static_cast<size_t*>(IOMalloc(n+sizeof(size_t)));if(!p)return nullptr;
        *p=n+sizeof(size_t);memset(p+1,0,n);return p+1;
    }
    static void freeZ(void *,void *memory){if(memory){auto p=static_cast<size_t*>(memory)-1;IOFree(p,*p);}}
    static bool run(OSObject *owner,BE201AirportWorker *){
        auto self=static_cast<ItlBE201*>(owner)->state;
        const unsigned capacity=4*1024*1024;
        auto image=static_cast<uint8_t*>(IOMalloc(capacity));
        if(!image){self->stopped(true);return true;}
        z_stream z{};z.next_in=const_cast<uint8_t*>(be201Firmware106);z.avail_in=sizeof(be201Firmware106);
        z.next_out=image;z.avail_out=capacity;z.zalloc=allocateZ;z.zfree=freeZ;
        bool valid=false;unsigned bytes=0;
        if(inflateInit(&z)==Z_OK){int result=inflate(&z,Z_FINISH);
            valid=result==Z_STREAM_END && !z.avail_in;bytes=unsigned(z.total_out);inflateEnd(&z);}
        Outcome outcome=SafeFailure;
        auto caps=valid?be201_airport::scanEbsCaps({image,bytes}):be201_airport::ScanEbsCaps{};
        struct ScanCaps {State *self;be201_airport::ScanEbsCaps caps;bool lar;} scanCaps{self,caps,valid && be201::firmwareLarSupported({image,bytes})};
        self->gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto value=static_cast<ScanCaps*>(argument);value->self->scanEbsPolicy.reset(value->caps);value->self->regulatoryLarSupported=value->lar;return kIOReturnSuccess;
        },&scanCaps);
        if(valid && be201PrepareNativeDevice(self->pci))
            outcome=be201RunNativeImage(self->pci,image,bytes,*self);
        IOLog("BE201 Airport firmware worker outcome=%u\n",unsigned(outcome));
        IOFree(image,capacity);
        if(outcome==SafeFailure)self->stopped(true);
        return outcome!=Unsafe;
    }
    bool stopping() override{return worker.stopRequested();}
    bool copyRequestedMac(uint8_t out[6]) override{
        // Written under the HAL gate before thread_call_enter, and never
        // changed until the prior worker has completed. Only a value leaves.
        if(!out || !requestedBootMacValid)return false;
        memcpy(out,requestedBootMac,6);return true;
    }
    void regulatory(const uint8_t *data,unsigned bytes,unsigned version) override{
        struct Value{State *self;const uint8_t *data;unsigned bytes,version;}value{this,data,bytes,version};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto v=static_cast<Value*>(argument);auto self=v->self;
            ++self->regulatoryEvents;
            if(!v->version){
                be201::ScanMccHint hint;hint.load({v->data,v->bytes});
                BE201Log::append("BE201-REG hint valid=%u mcc=0x%x source=%u associated=%u\n",hint.valid,hint.mcc,hint.source,self->associated);
                // Match Linux: repeated Wi-Fi hints cannot replace an associated domain.
                // 2026-12-03 exception: while the domain is still the world profile "00" (5 GHz passive-only, so no
                // directed probes for a hidden hotspot on ch36), take a Wi-Fi hint for a real country even when associated:
                // it only widens permissions. Linux reaches the same state via cfg80211 country IE; this port has no such path.
                const bool world=!self->scanRegulatory.valid || self->scanRegulatory.mcc==0x3030;
                const bool upgrade=hint.valid && hint.mcc!=0x3030 && hint.mcc!=0x5a5a && world;
                if(hint.valid && hint.source==5 && self->associated && !upgrade){++self->regulatoryIgnored;self->publish();self->publishLog();return kIOReturnSuccess;}
                if(hint.valid && hint.source==5 && self->associated && upgrade)++self->regulatoryWorldUpgrades;
                self->regulatoryHint=hint;self->scanRegulatory.reset();++self->regulatoryEpoch;
            }else{
                self->regulatoryVersion=v->version;self->scanRegulatory.load({v->data,v->bytes},v->version);++self->regulatoryEpoch;
            }
            BE201Log::append("BE201-REG valid=%u version=%u bytes=%u mcc=0x%x status=%u source=%u channels=%u\n",self->scanRegulatory.valid,v->version,v->bytes,self->scanRegulatory.mcc,self->scanRegulatory.status,self->scanRegulatory.source,self->scanRegulatory.count);
            self->publish();self->publishLog();return kIOReturnSuccess;
        },&value);
    }
    struct Ready {State *self;const uint8_t *mac,*nvm;unsigned bytes;Queues queues;};
    void ready(const uint8_t mac[6],const uint8_t *info,unsigned bytes,Queues queueInfo) override{
        Ready value{this,mac,info,bytes,queueInfo};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto value=static_cast<Ready*>(argument);auto self=value->self;be201::NvmInfo info;
            if(value->bytes!=sizeof(self->nvm) || !be201::nvmInfo({value->nvm,value->bytes},info))return kIOReturnBadArgument;
            memcpy(self->nvm,value->nvm,value->bytes);
            if(self->deferred && memcmp(self->ic()->ic_myaddr,value->mac,6)){
                self->failure=ENXIO;self->gate()->commandWakeup(&self->readyFlag);return kIOReturnBadArgument;
            }
            self->chains=info.tx&3;self->rxChains=info.rx&3;self->configureChannels();
            memcpy(self->ic()->ic_myaddr,value->mac,6);self->queues=value->queues;self->chains=info.tx&3;self->readyFlag=true;self->failure=0;
            self->commands.ready();self->publish();self->publishLog();self->gate()->commandWakeup(&self->readyFlag);return kIOReturnSuccess;
        },&value);
    }
    void applyFirmwareReorder(bool enabled){
        firmwareReorder=enabled;
        if(!enabled)reorderTrialDeadline=0;
        if(!ic()->ic_bss)return;
        for(unsigned tid=0;tid<16;++tid){
            auto ba=&ic()->ic_bss->ni_rx_ba[tid];
            if(!rxBAIds[tid] || ba->ba_state!=IEEE80211_BA_AGREED || !ba->ba_buf)continue;
            ba->ba_firmware_reorder=enabled;
            timeout_del(&ba->ba_gap_to);
            if(!enabled && ba->ba_gapwait)
                timeout_add_msec(&ba->ba_gap_to,IEEE80211_BA_GAP_TIMEOUT);
        }
    }
    void clearRxBA(){
        rxBAStart=rxBAStop=0;
        for(unsigned i=0;i<16;++i){rxBAIds[i]=0;
            if(rxBANodes[i]){auto node=rxBANodes[i];rxBANodes[i]=nullptr;ieee80211_release_node(ic(),node);}
        }
    }
    int beginRxBA(ieee80211_node *node,unsigned tid){
        ++rxBARequests;
        if(!node || tid>=16 || !rxBAEnabled || !htEnabled || !readyFlag || !associated || !authorized || closing ||
           node!=ic()->ic_bss || ic()->ic_state!=IEEE80211_S_RUN)return EOPNOTSUPP;
        if(rxBAIds[tid])return ENOSPC;
        if(rxBANodes[tid])return EBUSY;
        rxBANodes[tid]=ieee80211_ref_node(node);rxBAGenerations[tid]=transitionGeneration;
        rxBAStart|=1U<<tid;transitionTimer->setTimeoutMS(0);return EBUSY;
    }
    void endRxBA(unsigned tid){
        if(tid>=16)return;
        if(rxBANodes[tid]){auto node=rxBANodes[tid];rxBANodes[tid]=nullptr;ieee80211_release_node(ic(),node);}
        rxBAStart&=~(1U<<tid);
        if(rxBAIds[tid] && readyFlag && associated && !closing){rxBAStop|=1U<<tid;transitionTimer->setTimeoutMS(0);}
    }
    void processRxBA(){
        const unsigned stops=rxBAStop,starts=rxBAStart;rxBAStop&=~stops;rxBAStart&=~starts;
        const uint64_t generation=transitionGeneration;
        for(unsigned tid=0;tid<16;++tid){
            if(generation!=transitionGeneration || !readyFlag || closing)break;
            if((stops&(1U<<tid)) && rxBAIds[tid]){
                BE201RxBA cmd{};cmd.remove(tid);int result=command(0x16,5,cmd.bytes,sizeof(cmd.bytes));
                if(!result)rxBAIds[tid]=0;else ++rxBAErrors;
                BE201Log::append("BE201-RX-BA remove tid=%u result=%d\n",tid,result);
            }
            if(!(starts&(1U<<tid)))continue;
            auto node=rxBANodes[tid];uint64_t requested=rxBAGenerations[tid];rxBANodes[tid]=nullptr;
            if(!node)continue;
            auto ba=&node->ni_rx_ba[tid];auto buffer=ba->ba_buf;unsigned token=ba->ba_token;
            bool current=requested==generation && node==ic()->ic_bss && associated && authorized &&
                htEnabled && rxBAEnabled && ba->ba_state==IEEE80211_BA_REQUESTED && buffer;
            unsigned ssn=ba->ba_winstart,window=ba->ba_winsize,id=0;int result=ECANCELED;
            if(current){
                BE201RxBA cmd{};BE201CommandMailbox::Response reply{};
                if(!cmd.add(tid,ssn,window))result=EINVAL;
                else{result=commands.exchangeReply(0x16,5,cmd.bytes,sizeof(cmd.bytes),reply);
                    if(!result && !BE201RxBA::reply(reply.payload,reply.bytes,id))result=EIO;
                }
                bool live=generation==transitionGeneration && readyFlag && !closing && node==ic()->ic_bss &&
                    ba->ba_state==IEEE80211_BA_REQUESTED && ba->ba_buf==buffer && ba->ba_token==token;
                if(!result){
                    bool unique=true;for(unsigned j=0;j<16;++j)if(rxBAIds[j]==id+1)unique=false;
                    if(live && unique){rxBAIds[tid]=id+1;++rxBAAccepted;ieee80211_addba_req_accept(ic(),node,tid);ba->ba_firmware_reorder=firmwareReorder;}
                    else{BE201RxBA remove{};remove.remove(tid);
                        if(readyFlag && !closing)command(0x16,5,remove.bytes,sizeof(remove.bytes));result=ECANCELED;
                    }
                }
                if(result && live){++rxBAErrors;ieee80211_addba_req_refuse(ic(),node,tid);}
                BE201Log::append("BE201-RX-BA add tid=%u ssn=%u window=%u baid=%u result=%d live=%u\n",tid,ssn,window,id,result,live);
            }
            if(!current && node==ic()->ic_bss && ba->ba_state==IEEE80211_BA_REQUESTED && !rxBANodes[tid])
                ieee80211_addba_req_refuse(ic(),node,tid);
            ieee80211_release_node(ic(),node);
        }
        // Requests arriving during commandSleep belong to the next task invocation.
        for(unsigned tid=0;tid<16;++tid)if(rxBANodes[tid])rxBAStart|=1U<<tid;
    }
    void releaseRxBA(unsigned id,unsigned nssn,unsigned expectedTid,mbuf_list *frames){
        if(!rxBAEnabled || !readyFlag || closing || id>=32 || !ic()->ic_bss)return;
        for(unsigned tid=0;tid<16;++tid)if(rxBAIds[tid]==id+1){
            if(expectedTid<16 && expectedTid!=tid)return;
            auto ba=&ic()->ic_bss->ni_rx_ba[tid];
            if(ba->ba_state==IEEE80211_BA_AGREED && ba->ba_buf && BE201RxBA::forward(ba->ba_winstart,nssn)){
                ieee80211_ba_move_window(ic(),ic()->ic_bss,tid,nssn,frames);++rxBAReleases;
            }
            return;
        }
    }
    void receiveRelease(unsigned opcode,const uint8_t *record,unsigned bytes) override{
        BE201RxBA::Release release{};if(!BE201RxBA::release(opcode,record,bytes,release))return;
        struct Value{State*self;BE201RxBA::Release release;} value{this,release};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto v=static_cast<Value*>(argument);mbuf_list frames;ml_init(&frames);
            v->self->releaseRxBA(v->release.id,v->release.nssn,v->release.tid,&frames);
            v->self->rxDelivered+=ml_len(&frames);v->self->enqueueReceiveBatch(&frames);return kIOReturnSuccess;
        },&value);
    }
    void receive(const uint8_t *record,unsigned bytes) override{
        ieee80211_rxinfo info{};
        if(bytes>=64){unsigned a=record[40],b=record[41],energy=!a?b:(!b?a:(a<b?a:b));
            info.rxi_rssi=energy>=100?0:100-energy; // same normalization as legacy Iwx
            info.rxi_chan=record[42];info.rxi_tstamp=be201::le32(record+48);}
        struct Delivery {State *self;const uint8_t *record;unsigned bytes;ieee80211_rxinfo info;} value{this,record,bytes,info};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto value=static_cast<Delivery*>(argument);auto self=value->self;
            uint64_t stamp,timestamp;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&timestamp);
            self->beaconRates.observe(value->record,value->bytes,timestamp);
            BE201RxView view{};bool parsed=BE201RxView::parse(value->record,value->bytes,view);
            self->survey.observe(value->record,value->bytes,parsed);
            if(!parsed)++self->rxRejected;
            if(parsed && self->associated && self->ic()->ic_state==IEEE80211_S_RUN &&
               be201ForeignScanFrame(view.header,view.headerBytes,self->bss.peer)){
                ++self->foreignScanFrames;
            }
            // Generic input updates link statistics before rejecting unrelated data
            // or dispatching management frames. Only our AP may refresh this link.
            if(parsed && self->associated && self->ic()->ic_state==IEEE80211_S_RUN &&
               be201ForeignLinkFrame(view.header,view.headerBytes,self->bss.peer)){
                value->info.rxi_flags|=IEEE80211_RXI_SCAN_ONLY;++self->foreignLinkFrames;
            }
            if(value->bytes>=88 && (value->record[65]&0x40)){
                ++self->rxProtected;if(parsed)++self->rxProtectedAccepted;
                if(self->rxProtected<=12)BE201Log::append("BE201-AIRPORT encrypted RX parsed=%u status=0x%x bytes=%u flags1=0x%x flags2=0x%x state=%u\n",parsed,be201::le32(value->record+12),be201::le16(value->record),value->record[2],value->record[3],unsigned(self->ic()->ic_state));
            }
            if(parsed && view.headerBytes==24){
                unsigned subtype=view.header[0]&0xfc;
                if((subtype==0xc0 || subtype==0xa0) && view.bodyBytes>=2 && self->associated &&
                   !memcmp(view.header+10,self->bss.peer,6) && ((view.header[4]&1)||!memcmp(view.header+4,self->ic()->ic_myaddr,6))){
                    ++self->apDisconnects;self->lastAPDisconnectReason=be201::le16(view.body);self->publish();BE201Log::append("BE201-AIRPORT AP disconnect subtype=0x%x reason=%u state=%u\n",subtype,be201::le16(view.body),unsigned(self->ic()->ic_state));self->publishLog();}
                if(subtype==0xb0 && view.bodyBytes>=6){++self->authResponses;BE201Log::append("BE201-AIRPORT auth RX algorithm=%u transaction=%u status=%u state=%u\n",be201::le16(view.body),be201::le16(view.body+2),be201::le16(view.body+4),unsigned(self->ic()->ic_state));}
                if((subtype==0x10 || subtype==0x30) && view.bodyBytes>=6){++self->assocResponses;BE201Log::append("BE201-AIRPORT assoc RX status=%u aid=%u state=%u\n",be201::le16(view.body+2),be201::le16(view.body+4)&0x3fff,unsigned(self->ic()->ic_state));}
            }
            if(view.header && (view.header[0]&12)==8 && !view.hardwareCcmp && view.bodyBytes>=12){
                const uint8_t snap[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};
                if(!memcmp(view.body,snap,8)){++self->eapolRx;
                    unsigned keyInfo=(view.body[9]==3 && view.bodyBytes>=15)?(unsigned(view.body[13])<<8|view.body[14]):0;
                    BE201Log::append("BE201-AIRPORT EAPOL RX type=%u key_info=0x%x bytes=%u state=%u\n",view.body[9],keyInfo,view.bodyBytes,unsigned(self->ic()->ic_state));}
            }
            BE201RxAudit audit{};
            bool audited=BE201RxAudit::inspect(value->record,value->bytes,audit);
            if(audited){
                if(audit.group)++self->auditGroup;else ++self->auditUnicast;
                if(audit.qos)++self->auditQoS;if(audit.padded)++self->auditPad;
                if(audit.amsdu)++self->auditAMSDU;
                if(audit.currentIV)++self->auditCurrentIV;
                if(audit.alternateIV)++self->auditAlternateIV;
                if(!audit.currentIV && !audit.alternateIV)++self->auditNeitherIV;
            }
            // Only count protected unicast data from the current AP, not scan beacons.
            if(parsed && view.hardwareCcmp && !(view.header[4]&1) &&
               (be201::le16(view.header)&0x300)==0x200 && !memcmp(view.header+10,self->bss.peer,6)){
                self->rxDataBytes+=be201::le16(value->record);
                self->rxDataRate=be201::le32(value->record+36); // pinned RX descriptor v3 rate_n_flags
                unsigned mcs=0,halfMbps=0;
                be201_airport::VhtRate vht;
                if(be201_airport::vhtRate(self->rxDataRate,vht)){
                    ++self->rxVHT;++self->rxVHTWidth[vht.width];++self->rxVHTMCS[vht.mcs];++self->rxVHTNSS[vht.nss-1];++self->rxVHTGI[vht.sgi?1:0];
                }else if(be201_airport::htRate(self->rxDataRate,mcs,halfMbps) && mcs<16){++self->rxDataHT;++self->rxMCS[mcs];self->rxHTCounts.observe(self->rxDataRate);}
                else ++self->rxDataOther;
            }
            unsigned baid=127,nssn=0,tid=16;bool drop=false;
            if(self->rxBAEnabled && parsed && view.hardwareCcmp && (view.header[0]&0x80) &&
               !(view.header[0]&0x40) && !(view.header[4]&1) &&
               (be201::le16(view.header)&0x300)==0x200 && !memcmp(view.header+10,self->bss.peer,6)){
                unsigned reorder=be201::le32(value->record+16);baid=(reorder>>24)&127;nssn=reorder&4095;
                tid=view.header[24]&15;
                if(baid<32 && self->rxBAIds[tid]==baid+1){
                    // A-MSDU-in-A-MPDU is not advertised. Keep replay handling in net80211.
                    ++self->rxBAMatched;
                    const bool old=bool(reorder&0x80000000U),duplicate=bool(be201::le32(value->record+12)&(1U<<22)),amsdu=bool(value->record[3]&0x40);
                    // Linux mld validates duplicates by 802.11 retry/sequence state,
                    // rather than dropping solely on the firmware status hint.
                    // net80211 already performs BA duplicate/window checks before
                    // the per-TID retry/sequence check and CCMP replay validation.
                    drop=old || amsdu;
                    if(duplicate){++self->rxBAFirmwareDuplicateHints;if(!drop)++self->rxBAFirmwareHintPasses;}
                    if(old)++self->rxBAOldDrops;if(amsdu)++self->rxBAAMSDUDrops;
                    if(duplicate && self->rxBAFirmwareHintSamples++<8)
                        BE201Log::append("BE201-RX-BA hint duplicate=1 retry=%u seq=%u nssn=%u admitted=%u\n",bool(view.header[1]&8),be201::le16(view.header+22)>>4,nssn,!drop);
                    if(drop){++self->rxBADropped;
                        if(self->rxDropSamples++<8)BE201Log::append("BE201-RX-BA drop old=%u duplicate=%u amsdu=%u tid=%u seq=%u nssn=%u baid=%u\n",old,duplicate,amsdu,tid,be201::le16(view.header+22)>>4,nssn,baid);
                    }
                }else baid=127;
            }
            self->receiving=true;mbuf_list frames;ml_init(&frames);
            if(!drop && baid<32){
                auto ba=&self->ic()->ic_bss->ni_rx_ba[tid];unsigned target=0;
                unsigned sn=be201::le16(view.header+22)>>4;
                // The firmware NSSN is authoritative about an already-advanced
                // window. Admit this frame only after releasing earlier slots.
                if(ba->ba_state==IEEE80211_BA_AGREED && ba->ba_buf &&
                   BE201RxBA::preAdvance(ba->ba_winstart,ba->ba_winsize,sn,nssn,target)){
                    self->releaseRxBA(baid,target,tid,&frames);++self->rxBAPreAdvances;
                }
            }
            if(!drop && be201ReceiveIntoNet80211(self->hal->getController(),self->ic(),value->record,value->bytes,value->info,&frames))++self->rxFrames;
            if(!drop && baid<32)self->releaseRxBA(baid,nssn,tid,&frames);
            if(audited){
                unsigned delivered=ml_len(&frames);if(!delivered)++self->auditNoEthernet;
                unsigned &samples=self->htEnabled?self->auditHTSamples:self->auditLegacySamples;
                if(!audit.group && samples<(self->htEnabled?32U:8U)){
                    ++samples;
                    // Exactly 12 bytes after the MAC header: IV/alignment and at most 4 LLC bytes.
                    auto x=audit.sample;
                    BE201Log::append("BE201-RX-AUDIT ht=%u qos=%u pad=%u amsdu=%u sub=0x%x seq=0x%x tid=%u iv_current=%u iv_alternate=%u ethernet=%u status=0x%x raw12=%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x\n",
                        self->htEnabled,audit.qos,audit.padded,audit.amsdu,audit.subframe,audit.sequence,audit.tid,
                        audit.currentIV,audit.alternateIV,delivered,be201::le32(value->record+12),
                        x[0],x[1],x[2],x[3],x[4],x[5],x[6],x[7],x[8],x[9],x[10],x[11]);
                }
            }
            self->rxDelivered+=ml_len(&frames);
            self->enqueueReceiveBatch(&frames);
            self->receiving=false;
            if(self->ic()->ic_bss){auto key=&self->ic()->ic_bss->ni_pairwise_key;self->keyState.observe(0,key->k_tsc,key->k_rsc);}
            for(unsigned i=0;i<4;++i){auto key=&self->ic()->ic_nw_keys[i];self->keyState.observe(i+1,key->k_tsc,key->k_rsc);}
            return kIOReturnSuccess;
        },&value);
    }
    void enqueueReceiveBatch(mbuf_list *frames){
        ml_enlist(&rxBatch,frames);
        unsigned queued=ml_len(&rxBatch);if(queued>rxBatchPeak)rxBatchPeak=queued;
        if(queued>=rxBatchLimit)deliverReceiveBatch();
    }
    void deliverReceiveBatch(){
        if(ml_empty(&rxBatch))return;
        const bool wasReceiving=receiving;receiving=true;
        if_input(&ic()->ic_ac.ac_if,&rxBatch);++rxBatchFlushes;
        receiving=wasReceiving;
    }
    void flushReceive() override{
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            static_cast<State*>(argument)->deliverReceiveBatch();return kIOReturnSuccess;
        },this);
    }
    void scanCompleteStatus(const uint8_t *data,unsigned bytes) override{
        struct Completion {State *self;be201_airport::ScanCompletion info;bool valid,foreign;} value{this,{},false,false};
        value.valid=be201_airport::ScanCompletion::parse(data,bytes,value.info);
        value.foreign=data && bytes>=4 && be201::le32(data)!=0;
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto v=static_cast<Completion*>(argument);auto self=v->self;
            if(!self->scanning)return kIOReturnSuccess;
            if(v->foreign){++self->scanForeignCompletions;self->publish();return kIOReturnSuccess;}
            bool failed=self->scanEbsPolicy.failed;
            self->scanEbsPolicy.complete(v->valid,v->info,self->scanEbs);
            if(!failed && self->scanEbsPolicy.failed)++self->scanEbsFallbacks;
            self->scanSuccessful=v->valid && v->info.status==1;
            self->lastScanStatus=v->valid?v->info.status:0;
            self->lastScanEbsStatus=v->valid?v->info.ebs:255;
            if(!self->scanSuccessful)++self->scanFailures;
            BE201Log::append("BE201-SCAN result valid=%u status=%u ebs_status=%u requested_ebs=%u fallback=%u\n",v->valid,self->lastScanStatus,self->lastScanEbsStatus,self->scanEbs,self->scanEbsPolicy.failed);
            self->scanComplete();return kIOReturnSuccess;
        },&value);
    }
    void scanComplete() override{
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto self=static_cast<State*>(argument);if(self->scanning){
                self->scanning=false;self->scanStartedNs=0;++self->scanCompletions;
                if(self->scanSuccessful){uint64_t stamp;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&self->lastScanCompletedNs);}
                BE201Log::append("BE201-SCAN complete associated=%u state=%u\n",self->scanAssociated,unsigned(self->ic()->ic_state));
                ieee80211_end_scan(&self->ic()->ic_ac.ac_if);self->publish();self->publishLog();
            }
            return kIOReturnSuccess;
        },this);
    }
    bool takeCommand(unsigned sequence,BE201CommandMailbox::Command &command) override{return commands.take(sequence,command);}
    bool commandReply(uint64_t epoch,unsigned sequence,uint8_t opcode,uint8_t group,int status,const uint8_t *payload,unsigned bytes) override{
        struct Reply {State *self;uint64_t epoch;unsigned sequence;uint8_t opcode,group;int status;const uint8_t *payload;unsigned bytes;bool accepted;} value{this,epoch,sequence,opcode,group,status,payload,bytes,false};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto reply=static_cast<Reply*>(argument);auto self=reply->self;
            reply->accepted=self->commands.complete(reply->epoch,reply->sequence,reply->opcode,reply->group,reply->status,reply->payload,reply->bytes);
            if(reply->accepted)++self->commandReplies;return kIOReturnSuccess;
        },&value);return value.accepted;
    }
    bool takeFrame(bool mgmt,be201_airport::TxQueue::Frame &frame) override{
        IOInterruptState state=IOSimpleLockLockDisableInterrupt(txLock);
        bool result=(mgmt?management:data).take(frame);IOSimpleLockUnlockEnableInterrupt(txLock,state);return result;
    }
    void controlTransmitted(unsigned status) override{
        struct Result{State *self;unsigned status;} result{this,status};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto r=static_cast<Result*>(argument);auto s=r->self;
            if((r->status&255)==1 || (r->status&255)==2)++s->eapolPeerCompleted;else ++s->eapolPeerFailed;
            BE201Log::append("BE201-EAPOL peer completion status=0x%x completed=%u failed=%u\n",r->status,s->eapolPeerCompleted,s->eapolPeerFailed);
            s->publish();s->publishLog();return kIOReturnSuccess;
        },&result);
    }
    struct TxDone {State *self;unsigned count,status,retries,rate;bool management;};
    unsigned transmitWindow() override{
        IOInterruptState saved=IOSimpleLockLockDisableInterrupt(txLock);
        unsigned value=txWindow;IOSimpleLockUnlockEnableInterrupt(txLock,saved);return value;
    }
    void transmitted(bool mgmt,unsigned count,unsigned status,unsigned retries,unsigned rate) override{
        TxDone done{this,count,status,retries,rate,mgmt};gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto done=static_cast<TxDone*>(argument);auto self=done->self;auto ifp=&self->ic()->ic_ac.ac_if;
            self->txReclaimed+=done->count;self->lastTxStatus=done->status;self->lastTxRetries=done->retries;self->lastTxRate=done->rate;
            if(!done->management && ((done->status&255)==1 || (done->status&255)==2)) {
                unsigned htMcs=0,htRate=0;
                if(self->bss.ht.enabled && be201_airport::htRate(done->rate,htMcs,htRate) && self->ic()->ic_bss){
                    self->ic()->ic_bss->ni_txmcs=int(htMcs);self->lastDataRate=htRate;self->lastTxNSS=htMcs/8+1;
                }
                be201_airport::VhtRate vht;
                if(self->bss.vht.enabled && be201_airport::vhtRate(done->rate,vht) && self->ic()->ic_bss){
                    self->ic()->ic_bss->ni_txmcs=int(vht.mcs);self->ic()->ic_bss->ni_vht_ss=int(vht.nss);
                    self->lastDataRate=vht.halfMbps;self->lastTxNSS=vht.nss;
                }
                unsigned rate=be201LegacyRateHalfMbps(done->rate);
                if(rate && self->ic()->ic_bss){
                    self->lastDataRate=rate;self->lastTxNSS=1;auto node=self->ic()->ic_bss;
                    for(unsigned i=0;i<node->ni_rates.rs_nrates;++i)
                        if((node->ni_rates.rs_rates[i]&IEEE80211_RATE_VAL)==rate){node->ni_txrate=i;break;}
                }
            }
            if(done->management || (done->status&255)>2){BE201Log::append("BE201-AIRPORT TX management=%u count=%u status=0x%x retries=%u rate=0x%x state=%u\n",done->management,done->count,done->status,done->retries,done->rate,unsigned(self->ic()->ic_state));self->publishLog();}
            if((done->status&255)!=1 && (done->status&255)!=2){++self->txFailures;if(ifp->netStat)++ifp->netStat->outputErrors;}
            self->resumeOutput();return kIOReturnSuccess;
        },&done);
    }
    void stopped(bool safe) override{
        struct Stop {State *self;bool safe;} value{this,safe};
        gate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
            auto value=static_cast<Stop*>(argument);auto self=value->self;
            ml_purge(&self->rxBatch);self->scanRegulatory.reset();self->regulatoryHint.reset();self->regulatoryVersion=0;self->regulatoryLarSupported=false;++self->regulatoryEpoch;self->scanActiveChannels=0;self->readyFlag=false;self->failure=ENXIO;self->scanning=false;
            self->ic()->ic_ac.ac_if.if_flags&=~IFF_RUNNING;
            if(value->safe){
                self->commands.verifiedShutdown();self->keyState.reset();self->clearPendingKeys();self->pendingKeyDelete=0;
                be201_airport::wipe(self->ic()->ic_nw_keys,sizeof(self->ic()->ic_nw_keys));
                if(self->ic()->ic_bss){auto node=self->ic()->ic_bss;
                    be201_airport::wipe(&node->ni_pairwise_key,sizeof(node->ni_pairwise_key));
                    node->ni_flags&=~IEEE80211_NODE_TXRXPROT;node->ni_port_valid=0;}
                self->associated=self->authorized=false;
            }else self->commands.stopAccepting();
            self->gate()->commandWakeup(&self->readyFlag);
            self->publish();
            self->publishLog();
            ieee80211_set_link_state(self->ic(),LINK_STATE_DOWN);return kIOReturnSuccess;
        },&value);
    }
    int command(uint8_t opcode,uint8_t group,const void *payload,unsigned bytes){
        if(opcode==5 && group==3 && bytes==sizeof(be201_mac::iwl_session_prot_cmd))
            BE201Log::append("BE201-AIRPORT session action=%u duration_TU=%u state=%u\n",be201::le32(static_cast<const uint8_t*>(payload)+4),be201::le32(static_cast<const uint8_t*>(payload)+12),unsigned(ic()->ic_state));
        int result=BE201AirportCommandBridge::exchange(&commands,opcode,group,payload,bytes);
        if(result)BE201Log::append("BE201-AIRPORT command opcode=%02x group=%02x error=%d state=%u\n",opcode,group,result,unsigned(ic()->ic_state));
        if(!result && transitioning && executingGeneration!=transitionGeneration)return ECANCELED;
        return result;
    }
    int addQueue(bool mgmt){
        be201_mac::iwl_scd_queue_cfg_cmd command{};
        if(mgmt)be201::peerQueue(command,queues.managementBC,queues.managementTFD);
        else be201::dataQueue(command,queues.dataBC,queues.dataTFD);
        BE201CommandMailbox::Response response{};
        int result=commands.exchangeReply(23,5,&command,sizeof(command),response);
        uint16_t id=0,flags=0,pointer=0;
        if(!result && (!be201::queueResponse({response.payload,response.bytes},id,flags,pointer)||pointer||id>255))result=EIO;
        if(!result)(mgmt?managementAdded:dataAdded)=true;
        return result;
    }
    void refreshRegulatory(){
        if(scanRegulatory.valid || regulatoryRefreshing || regulatoryVersion!=9 ||
           regulatoryAttemptEpoch==regulatoryEpoch || !readyFlag || closing)return;
        regulatoryAttemptEpoch=regulatoryEpoch;
        const uint64_t epoch=regulatoryEpoch,generation=transitionGeneration;
        uint8_t request[28];regulatoryHint.command(request);
        BE201CommandMailbox::Response reply{};regulatoryRefreshing=true;
        int result=commands.exchangeReply(0xc8,1,request,sizeof request,reply);
        regulatoryRefreshing=false;++regulatoryRefreshes;
        if(epoch!=regulatoryEpoch || generation!=transitionGeneration || !readyFlag || closing){++regulatoryStale;return;}
        if(result || !scanRegulatory.load({reply.payload,reply.bytes},regulatoryVersion))++regulatoryRefreshFailures;
        else if(scanRegulatory.valid && scanRegulatory.mcc!=0x3030 && scanRegulatory.mcc!=0x5a5a && regulatoryHint.valid &&
                regulatoryHint.mcc!=0x3030)rememberedCountry=regulatoryHint; // v5g: reused after the next firmware load
        BE201Log::append("BE201-REG refresh result=%d valid=%u bytes=%u mcc=0x%x source=%u channels=%u active=%u\n",result,scanRegulatory.valid,reply.bytes,scanRegulatory.mcc,scanRegulatory.source,scanRegulatory.count,scanRegulatory.activeCount({nvm,sizeof nvm},regulatoryLarSupported));
        publish();publishLog();
    }
    // 2026-12-01: firmware SCAN_ABORT_UMAC (LONG_GROUP 0x0e, iwl_umac_scan_abort {le32 uid, le32 flags}); our
    // scan requests use uid 0. The firmware then reports SCAN_COMPLETE_UMAC (aborted) through scanCompleteStatus.
    int abortScanForJoin(){
        if(!scanning || survey.enabled || scanAssociated || closing || !readyFlag)return -1;
        struct {uint32_t uid,flags;} abort{0,0};
        int result=command(0x0e,1,&abort,sizeof abort);
        ++joinScanAborts;if(result)++joinScanAbortFailures;joinScanAbortLast=result;
        BE201Log::append("BE201-SCAN abort for join result=%d join_channel=%u\n",result,unsigned(ic()->ic_wcl_join_channel));
        publish();publishLog();return result;
    }
    // v5g: SCAN_COMPLETE normally arrives within ~5 s unassociated (41 channels x 110 ms) and ~15 s for a
    // fragmented associated scan. A lost completion left `scanning` set forever: every later request returned 0
    // without scanning, so the Wi-Fi menu showed no networks until a reboot (9350, 2026-12-05 resume).
    static constexpr uint64_t scanWatchdogNs=30000000000ULL;
    bool scanStuck(){
        if(!scanning || !scanStartedNs || survey.enabled)return false;
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
        return now>scanStartedNs && now-scanStartedNs>=scanWatchdogNs;
    }
    int startScan(){
        if(scanStuck()){
            struct {uint32_t uid,flags;} abort{0,0};
            int result=readyFlag && !closing?command(0x0e,1,&abort,sizeof abort):ENXIO;
            ++scanWatchdogs;if(result)++scanWatchdogAbortFailures;
            BE201Log::append("BE201-SCAN watchdog: no completion after %u s, abort result=%d; clearing scan state\n",unsigned(scanWatchdogNs/1000000000ULL),result);
            scanning=false;scanStartedNs=0;publish();publishLog();
        }
        if(scanning || regulatoryRefreshing)return 0;
        if(associated && authorized && ic()->ic_state==IEEE80211_S_RUN && !survey.enabled){
            const uint64_t generation=transitionGeneration;refreshRegulatory();
            if(generation!=transitionGeneration || !readyFlag || closing)return ECANCELED;
        }else if(!associated && !survey.enabled && regulatoryVersion==9 && earlyRegulatoryTries<2 &&
                 regulatoryHint.valid && regulatoryHint.mcc!=0x3030 &&
                 (!scanRegulatory.valid || scanRegulatory.mcc==0x3030)){
            // v5g: apply a real country before association, as Linux does for LAR hints while unassociated
            // (iwl_mvm_rx_chub_update_mcc only ignores Wi-Fi hints when associated). Without it every scan
            // after a firmware load stays passive under the world profile until the first association.
            ++earlyRegulatoryTries;++regulatoryEarlyRefreshes;
            if(scanRegulatory.valid){scanRegulatory.reset();++regulatoryEpoch;}
            const uint64_t generation=transitionGeneration;refreshRegulatory();
            if(generation!=transitionGeneration || !readyFlag || closing)return ECANCELED;
        }
        // The firmware request contains all NVM channels independently of stack
        // mode. Keep negotiated RUN mode/ERP intact during associated scans.
        if(ic()->ic_state!=IEEE80211_S_RUN){
            int mode=ieee80211_setmode(ic(),IEEE80211_MODE_AUTO);if(mode)return mode;
        }
        auto request=static_cast<be201_scan::iwl_scan_req_umac_v18*>(IOMalloc(sizeof(be201_scan::iwl_scan_req_umac_v18)));
        if(!request)return ENOMEM;
        scanAssociated=associated && authorized && ic()->ic_state==IEEE80211_S_RUN;
        // Traffic can begin just after scan selection. Preserve short off-channel
        // visits on every authorized connection, including a currently idle one.
        scanFragmented=scanAssociated && !survey.enabled;
        scanEbs=scanEbsPolicy.use(scanAssociated,survey.enabled,scanFragmented);
        // 2026-12-04: a named-network (directed) WCL scan must actually probe and wait for the
        // answer (hidden iPhone hotspot sends its SSID only in probe responses): no energy-based scan.
        const bool directedWanted=!survey.enabled && ic()->ic_wcl_scan_requested && ic()->ic_wcl_scan_active && ic()->ic_wcl_scan_ssid_length;
        if(directedWanted && scanEbs){scanEbs=false;++directedEbsSkipped;}
        scanSuccessful=true;
        // WCL join: scan only the candidate's channel (one pass, see ieee80211_end_scan). The builder rejects
        // a channel outside the NVM profile; fall back to every channel then.
        const unsigned joinChannel=(!survey.enabled && !scanAssociated)?ic()->ic_wcl_join_channel:0;
        bool valid=be201::passiveScan(*request,{nvm,sizeof(nvm)},ic()->ic_myaddr,scanAssociated,survey.enabled?survey.channel:joinChannel,survey.enabled&&survey.longDwell?220:110,scanFragmented,scanEbs);
        if(!valid && joinChannel){ic()->ic_wcl_join_channel=0;
            valid=be201::passiveScan(*request,{nvm,sizeof(nvm)},ic()->ic_myaddr,scanAssociated,0,110,scanFragmented,scanEbs);}
        if(valid && joinChannel && ic()->ic_wcl_join_channel){++joinChannelScans;ic()->ic_wcl_join_channel_used=true;}
        scanActiveChannels=valid?be201::enableActiveScan(*request,{nvm,sizeof nvm},ic()->ic_myaddr,scanRegulatory,scanAssociated && !survey.enabled,regulatoryLarSupported):0;
        if(valid && directedWanted){
            if(ic()->ic_wcl_scan_restricted){
                unsigned before=request->scan_params.channel_params.count;
                unsigned kept=be201::restrictScanChannels(*request,ic()->ic_wcl_scan_channels);
                if(kept && kept<before){++directedRestricted;directedRestrictedChannels=kept;}
            }
            unsigned directed=be201::enableDirectedScan(*request,{nvm,sizeof nvm},ic()->ic_myaddr,scanRegulatory,
                ic()->ic_wcl_scan_ssid,ic()->ic_wcl_scan_ssid_length,regulatoryLarSupported);
            if(directed){scanActiveChannels=directed;++directedScans;directedScanChannels=directed;
                request->scan_params.general_params.flags&=~(1U<<7); // full active dwell, no adaptive cut-off
            }
        }
        if(valid){++scanRequests;if(scanAssociated)++associatedScanRequests;
            if(scanFragmented)++fragmentedScanRequests;
            if(scanEbs)++scanEbsRequests;
            BE201Log::append("BE201-SCAN start associated=%u channels=%u max_out_ms=%u suspend_ms=%u state=%u fragments=%u ebs=%u active=%u flags=0x%x\n",
                scanAssociated,request->scan_params.channel_params.count,
                request->scan_params.general_params.max_out_of_time[0],request->scan_params.general_params.suspend_time[0],unsigned(ic()->ic_state),request->scan_params.general_params.num_of_fragments[0],scanEbs,scanActiveChannels,request->scan_params.general_params.flags);}
        scanning=valid;
        if(valid){uint64_t stamp;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&scanStartedNs);}
        int result=valid?command(13,1,request,sizeof(*request)):EINVAL;
        IOFree(request,sizeof(*request));if(result){scanning=false;++scanFailures;if(scanEbs && !scanEbsPolicy.failed){scanEbsPolicy.failed=true;++scanEbsFallbacks;}}publish();publishLog();return result;
    }
    int authorize(){
        be201_mac::iwl_mac_config_cmd mac;be201_mac::iwl_sta_cfg_cmd station;be201::TlcConfigV6 tlc;
        if(!be201_airport::mac(mac,bss,true,true)||!be201_airport::station(station,bss,true,true)||
            !be201::tlcConfig(tlc,uint16_t(bss.legacyRates),chains,&bss.ht,&bss.vht))return EINVAL;
        int result=command(8,3,&mac,sizeof(mac));if(!result)result=command(10,3,&station,sizeof(station));
        if(!result)result=configureMacPower();
        if(!result)result=command(15,5,&tlc,sizeof(tlc));if(!result){tlcFlags=tlc.flags;authorized=true;failure=0;}
        if(result && result!=ECANCELED && bss.vht.enabled)memcpy(vhtRejectedPeer,bss.peer,6);
        BE201Log::append("BE201-AIRPORT authorize result=%d authorized=%u aid=%u\n",result,authorized,bss.aid);publishLog();return result;
    }
    int configureMacPower(){
        be201::MacPowerConfigV3 profile;
        if(!associated || !bss.valid() || !be201::macPowerCam(profile,bss.beaconTU,bss.dtimPeriod))return EINVAL;
        const auto snapshot=bss;const uint64_t generation=transitionGeneration;
        const int result=command(0xa9,1,&profile,sizeof(profile));
        if(generation!=transitionGeneration || !associated || memcmp(snapshot.peer,bss.peer,6)){
            ++macPowerStale;return ECANCELED;
        }
        macPowerLastResult=result;macPowerApplied=!result;
        if(!result){macKeepAlive=be201::le16(&profile.keepAliveSeconds);++macPowerUpdates;}
        else ++macPowerFailures;
        BE201Log::append("BE201-MAC-POWER flags=0 keep_alive_seconds=%u result=%d\n",be201::le16(&profile.keepAliveSeconds),result);
        publish();publishLog();return result;
    }
    be201_airport::LinkParameters selectedLinkParameters(){
        auto node=ic()->ic_bss;
        return be201_airport::captureLinkParameters(ic(),node,node && bool(node->ni_flags&IEEE80211_NODE_QOS),
            bool(ic()->ic_flags&IEEE80211_F_USEPROT),bss.ht.enabled,bss.ht.width,linkLegacyTrial);
    }
    void pollLinkParameters(uint64_t now){
        if(linkTrialDeadline && now>=linkTrialDeadline){linkLegacyTrial=false;linkTrialDeadline=0;}
        if(!readyFlag || closing || !associated || !authorized || ic()->ic_state!=IEEE80211_S_RUN ||
           !ic()->ic_bss || transitioning || pendingTransition || scanning)return;
        const auto next=selectedLinkParameters();
        if(linkAppliedValid && next.same(appliedLink))return;
        // A timed-out command has ambiguous ownership. Do not flood retries;
        // retry only a changed profile or a new association.
        if(linkAttemptValid && linkLastResult && next.same(attemptedLink))return;
        pendingLinkParameters=true;transitionTimer->setTimeoutMS(0);
    }
    void processLinkParameters(){
        if(!pendingLinkParameters)return;
        pendingLinkParameters=false;
        if(!readyFlag || closing || !associated || !authorized || ic()->ic_state!=IEEE80211_S_RUN ||
           !ic()->ic_bss || pendingTransition || scanning)return;
        auto snapshot=bss;snapshot.parameters=selectedLinkParameters();
        if(linkAppliedValid && snapshot.parameters.same(appliedLink))return;
        be201_mac::iwl_link_config_cmd cmd;
        if(!be201_airport::link(cmd,snapshot,true,true))return;
        be201_airport::put(&cmd.modify_mask,0xc,4); // QoS + protection only
        const uint64_t generation=transitionGeneration;
        const int result=command(9,3,&cmd,sizeof(cmd));
        if(generation!=transitionGeneration || !readyFlag || closing || !associated || !ic()->ic_bss ||
           memcmp(snapshot.peer,ic()->ic_bss->ni_bssid,6)){
            ++linkStaleCompletions;return;
        }
        attemptedLink=snapshot.parameters;linkAttemptValid=true;linkLastResult=result;
        if(!result){appliedLink=snapshot.parameters;linkAppliedValid=true;++linkUpdates;}
        else{++linkFailures;linkAppliedValid=false;}
        BE201Log::append("BE201-LINK parameters legacy=%u qos=%u protection=0x%x source_valid=%u result=%d\n",
            snapshot.parameters.legacy,snapshot.parameters.qos,snapshot.parameters.protection,snapshot.parameters.sourceValid,result);
        publish();publishLog();
    }
    bool copyBss(bool negotiated=false){
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
        unsigned rateSource=0;bool valid=be201AirportBss(ic(),ic()->ic_bss,bss,&beaconRates,now,&rateSource);
        if(valid && htEnabled && ic()->ic_bss && (ic()->ic_bss->ni_flags&IEEE80211_NODE_HT)){
            auto node=ic()->ic_bss;
            bss.ht=be201_airport::ht20Profile(node->ni_rxmcs,chains==3?2:1,node->ni_htcaps,node->ni_ampdu_param);
            if(negotiated && (width40Enabled || vhtPeerEligible) && (node->ni_chw==IEEE80211_CHAN_WIDTH_40 || node->ni_chw==IEEE80211_CHAN_WIDTH_80))bss.ht=be201_airport::widen40(bss.ht,node->ni_htcaps,node->ni_htop0,
                be201_airport::nvm40Offset(nvm,sizeof(nvm),bss.channel));
            valid=bss.ht.enabled && bss.ht.valid();
            if(negotiated && (node->ni_flags&IEEE80211_NODE_VHT)){
                unsigned width=node->ni_chw==IEEE80211_CHAN_WIDTH_20?0:node->ni_chw==IEEE80211_CHAN_WIDTH_40?1:node->ni_chw==IEEE80211_CHAN_WIDTH_80?2:3;
                valid=valid && vhtPeerEligible && scanRegulatory.permits80({nvm,sizeof nvm},bss.channel) &&
                    (width==0 || bss.ht.width==1) && be201_airport::vhtProfile(bss.vht,le16toh(node->ni_vht_mcsinfo.rx_mcs_map),
                        bss.ht.mcs[1]?2:1,node->ni_vhtcaps,width,bss.channel,node->ni_vht_chan1,bss.ht.control);
                if(!valid){memcpy(vhtRejectedPeer,bss.peer,6);BE201Log::append("BE201-VHT reject negotiated width=%u channel=%u; next association uses HT\n",width,bss.channel);}
            }
        }
        BE201Log::append("BE201-AIRPORT HT enabled=%u negotiated=%u mcs=%x/%x sgi=%u smps_protect=%u width=%u control=%u ldpc=%u\n",htEnabled,bss.ht.enabled,bss.ht.mcs[0],bss.ht.mcs[1],bss.ht.sgi,bss.ht.mimoProtection,bss.ht.width?40:20,bss.ht.control,bss.ht.ldpc);
        valid=valid && (be201_airport::nvmLegacyProfile(nvm,sizeof(nvm),bss.channel)&1);
        BE201Log::append("BE201-AIRPORT BSS valid=%u channel=%u rates=0x%x basic=0x%x advertised=%u rate_source=%u beacon_TU=%u mode=%u peer=%02x:%02x:%02x:%02x:%02x:%02x\n",valid,bss.channel,bss.legacyRates,bss.basicRates,bool(rateSource),rateSource,bss.beaconTU,unsigned(ic()->ic_curmode),bss.peer[0],bss.peer[1],bss.peer[2],bss.peer[3],bss.peer[4],bss.peer[5]);
        BE201Log::append("BE201-VHT eligible=%u negotiated=%u width=%u control=%u mcs=%x/%x\n",vhtPeerEligible,bss.vht.enabled,20U<<bss.width(),bss.control(),bss.vht.mcs[0],bss.vht.mcs[1]);
        if(!valid)publishLog();return valid;
    }
    int transition(ieee80211_state next,int argument){
        if(!readyFlag)return ENXIO;
        if(next==IEEE80211_S_SCAN){
            if(contextDirty){
                commands.stopAccepting();IOReturn stopped=worker.stop();if(stopped!=kIOReturnSuccess)return EIO;
                if(closing)return ECANCELED;
                IOInterruptState saved=IOSimpleLockLockDisableInterrupt(txLock);management.stop();data.stop();IOSimpleLockUnlockEnableInterrupt(txLock,saved);
                stackNewState(ic(),IEEE80211_S_INIT,-1);int result=boot();if(result)return result;
                saved=IOSimpleLockLockDisableInterrupt(txLock);management.start();data.start();IOSimpleLockUnlockEnableInterrupt(txLock,saved);
                ic()->ic_ac.ac_if.if_flags|=IFF_UP|IFF_RUNNING;
            }
            // Firmware scans every supported channel. Suppress the stack's nested
            // per-channel SCAN request, which otherwise invalidates our own command.
            preparingScan=true;ic()->ic_flags&=~IEEE80211_F_ASCAN;
            int result=stackNewState(ic(),next,argument);
            ic()->ic_flags&=~IEEE80211_F_ASCAN;preparingScan=false;
            return result?result:startScan();
        }
        if(next==IEEE80211_S_AUTH){
            linkAppliedValid=linkAttemptValid=false;pendingLinkParameters=false;
            linkLegacyTrial=false;linkTrialDeadline=0;linkLastResult=0;
            if(width40Enabled && ic()->ic_bss && ic()->ic_bss->ni_chan &&
               (ieee80211_chan2ieee(ic(),ic()->ic_bss->ni_chan)<=14 ||
                !widthPeer.matches(ic()->ic_bss->ni_bssid))){
                width40Enabled=false;htTrialDeadline=0;releaseWidthPeer();configureChannels();
            }
            if(contextDirty){
                commands.stopAccepting();if(worker.stop()!=kIOReturnSuccess || closing)return ECANCELED;
                IOInterruptState saved=IOSimpleLockLockDisableInterrupt(txLock);management.stop();data.stop();IOSimpleLockUnlockEnableInterrupt(txLock,saved);
                int result=boot();if(result)return result;
                saved=IOSimpleLockLockDisableInterrupt(txLock);management.start();data.start();IOSimpleLockUnlockEnableInterrupt(txLock,saved);
                ic()->ic_ac.ac_if.if_flags|=IFF_UP|IFF_RUNNING;
            }
            if(vhtRequested && htEnabled){
                const uint64_t generation=transitionGeneration;refreshRegulatory();
                if(generation!=transitionGeneration || closing || !readyFlag)return ECANCELED;
            }
            vhtPeerEligible=false;
            auto node=ic()->ic_bss;
            if(vhtRequested && htEnabled && !width40Enabled && node && node->ni_chan &&
               memcmp(vhtRejectedPeer,node->ni_bssid,6) && (node->ni_flags&IEEE80211_NODE_VHTCAP) &&
               (le16toh(node->ni_vht_mcsinfo.rx_mcs_map)&3)!=3 && (le16toh(node->ni_vht_mcsinfo.tx_mcs_map)&3)!=3){
                unsigned ch=ieee80211_chan2ieee(ic(),node->ni_chan);
                // Only USE_HT or an80MHz operation with our supported center.
                // Reject original160/80+80 encodings before advertising VHT.
                vhtPeerEligible=scanRegulatory.permits80({nvm,sizeof nvm},ch) &&
                    (node->ni_vht_chanwidth==0 || (node->ni_vht_chanwidth==1 && node->ni_vht_chan1==be201_airport::center80(ch)));
            }
            configureChannels();
            if(!copyBss())return EINVAL;
            contextDirty=true;
            BE201Log::append("BE201-AIRPORT AUTH channel=%u rates=0x%x basic=0x%x chains=%u\n",bss.channel,bss.legacyRates,bss.basicRates,chains);
            be201_mac::iwl_link_config_cmd link;be201_mac::iwl_sta_cfg_cmd station;
            int result=programmedPhy.apply(bss,true,[this](const be201_mac::iwl_phy_context_cmd &phy){return command(8,1,&phy,sizeof(phy));});
            if(result)return result;
            be201_airport::link(link,bss,false,false);result=command(9,3,&link,sizeof(link));if(result)return result;
            be201_airport::link(link,bss,true,false);result=command(9,3,&link,sizeof(link));if(result)return result;
            be201_airport::station(station,bss,false);result=command(10,3,&station,sizeof(station));if(result)return result;
            // Linux mld configures TLC as part of station creation, before authentication TX.
            be201::TlcConfigV6 initialTlc;
            if(!be201::tlcConfig(initialTlc,uint16_t(bss.legacyRates),chains))return EINVAL;
            result=command(15,5,&initialTlc,sizeof(initialTlc));if(result)return result;
            be201_mac::iwl_session_prot_cmd session;be201::sessionProtection(session);
            result=command(5,3,&session,sizeof(session));if(result)return result;
            if(!managementAdded){result=addQueue(true);if(result)return result;}
        }
        if(next==IEEE80211_S_RUN){
            if(!copyBss(true)||!bss.aid)return EINVAL;
            bss.parameters=selectedLinkParameters();
            int result=programmedPhy.apply(bss,false,[this](const be201_mac::iwl_phy_context_cmd &phy){return command(8,1,&phy,sizeof(phy));});
            if(result){if(bss.vht.enabled)memcpy(vhtRejectedPeer,bss.peer,6);return result;}
            be201_mac::iwl_mac_config_cmd mac;be201_mac::iwl_sta_cfg_cmd station;be201_mac::iwl_link_config_cmd link;
            be201_airport::mac(mac,bss,true,false);be201_airport::station(station,bss,true);be201_airport::link(link,bss,true,true);
            result=command(8,3,&mac,sizeof(mac));if(!result)result=command(10,3,&station,sizeof(station));
            if(!result)result=command(9,3,&link,sizeof(link));if(result)return result;
            appliedLink=attemptedLink=bss.parameters;linkAppliedValid=linkAttemptValid=true;linkLastResult=0;++linkUpdates;
            if(!dataAdded){result=addQueue(false);if(result)return result;}associated=true;
            be201_mac::iwl_session_prot_cmd session;be201::sessionProtection(session);session.duration_tu=2929; // exact association extension proven in native stage44
            result=command(5,3,&session,sizeof(session));if(result)return result;
            if(!(ic()->ic_flags&IEEE80211_F_RSNON)){result=authorize();if(result)return result;}
        }
        if(next==IEEE80211_S_INIT){linkAppliedValid=linkAttemptValid=pendingLinkParameters=false;linkLegacyTrial=false;linkTrialDeadline=0;clearRxBA();macPowerApplied=false;associated=authorized=false;ieee80211_set_link_state(ic(),LINK_STATE_DOWN);}
        return stackNewState(ic(),next,argument);
    }
    void clearPendingKeys(){
        pendingKeyInstall=0;
        be201_airport::wipe(pendingKeys,sizeof(pendingKeys));
        be201_airport::wipe(pendingKeyGenerations,sizeof(pendingKeyGenerations));
        be201_airport::wipe(pendingKeyPeers,sizeof(pendingKeyPeers));
    }
    bool connectingForKey(){
        auto node=ic()->ic_bss;
        if(!readyFlag || closing || !node || !(node->ni_associd&0x3fff) ||
           ic()->ic_state!=IEEE80211_S_ASSOC || memcmp(node->ni_bssid,bss.peer,6))return false;
        // The AP has accepted association, but firmware commands can sleep
        // before stackNewState publishes RUN. A fast msg3 may arrive there.
        // Only the queued/current RUN for this exact association may own it.
        return (!transitioning && pendingTransition && desired==IEEE80211_S_RUN) ||
            (transitioning && !pendingTransition && executingState==IEEE80211_S_RUN &&
             executingGeneration==transitionGeneration);
    }
    int deferKey(const ieee80211_key *key,unsigned index){
        auto node=ic()->ic_bss;
        const bool connected=readyFlag && associated && !closing && !pendingTransition &&
            ic()->ic_state==IEEE80211_S_RUN;
        if(!node || index>=5 || !transitionTimer || (!connected && !connectingForKey()))return ENXIO;
        if(installingSlot==index)return ENOBUFS;
        if(pendingKeyInstall&(1U<<index)){
            // Do not replace an accepted request. Identical replay keeps the
            // highest counters and the existing completion promise.
            auto &old=pendingKeys[index];
            if(pendingKeyGenerations[index]!=transitionGeneration ||
               memcmp(pendingKeyPeers[index],node->ni_bssid,6) ||
               old.k_flags!=key->k_flags || memcmp(old.k_key,key->k_key,16))return ENOBUFS;
            if(key->k_tsc>old.k_tsc)old.k_tsc=key->k_tsc;
            for(unsigned tid=0;tid<IEEE80211_NUM_TID;++tid)
                if(key->k_rsc[tid]>old.k_rsc[tid])old.k_rsc[tid]=key->k_rsc[tid];
            return EBUSY;
        }
        auto &copy=pendingKeys[index];
        copy.k_id=key->k_id;copy.k_cipher=key->k_cipher;copy.k_flags=key->k_flags;
        copy.k_len=key->k_len;copy.k_tsc=key->k_tsc;
        memcpy(copy.k_rsc,key->k_rsc,sizeof(copy.k_rsc));memcpy(copy.k_key,key->k_key,16);
        pendingKeyGenerations[index]=transitionGeneration;
        memcpy(pendingKeyPeers[index],node->ni_bssid,6);
        pendingKeyInstall|=1U<<index;++keyDeferrals;
        transitionTimer->setTimeoutMS(0);return EBUSY;
    }
    int processPendingKeys(){
        if(receiving)return 0;
        unsigned work=pendingKeyInstall;
        bool completed=false;uint64_t completedGeneration=0;uint8_t completedPeer[6]{};
        for(unsigned index=0;index<5;++index)if(work&(1U<<index)){
            ieee80211_key key=pendingKeys[index];
            const uint64_t generation=pendingKeyGenerations[index];
            uint8_t peer[6];memcpy(peer,pendingKeyPeers[index],6);
            pendingKeyInstall&=~(1U<<index);
            be201_airport::wipe(&pendingKeys[index],sizeof(pendingKeys[index]));
            pendingKeyGenerations[index]=0;be201_airport::wipe(pendingKeyPeers[index],6);
            auto node=ic()->ic_bss;
            const bool current=readyFlag && associated && !closing && !pendingTransition &&
                generation==transitionGeneration && ic()->ic_state==IEEE80211_S_RUN &&
                node && !memcmp(peer,node->ni_bssid,6);
            int result=ECANCELED;
            if(current){
                installingKey=key;installingSlot=index;
                result=ItlBE201::setKey(ic(),node,&key);
                installingSlot=5;be201_airport::wipe(&installingKey,sizeof(installingKey));
            }
            node=ic()->ic_bss; // the firmware command may release the gate
            if(!readyFlag || !associated || closing || pendingTransition ||
                generation!=transitionGeneration || ic()->ic_state!=IEEE80211_S_RUN ||
                !node || memcmp(peer,node->ni_bssid,6))result=ECANCELED;
            if(!result){
                auto live=index?&ic()->ic_nw_keys[index-1]:&node->ni_pairwise_key;
                if(live->k_cipher!=IEEE80211_CIPHER_CCMP || live->k_len!=16 ||
                   memcmp(live->k_key,key.k_key,16))result=ECANCELED;
                else keyState.restore(index,live->k_tsc,live->k_rsc);
            }
            be201_airport::wipe(&key,sizeof(key));
            if(result){
                if(result!=ECANCELED){
                    clearPendingKeys();
                    ++keyDeferredFailures;failure=result;
                    if(node)node->ni_port_valid=0;
                    ieee80211_set_link_state(ic(),LINK_STATE_DOWN);
                    // Fail this association rather than leaving a promised
                    // key completion permanently pending.
                    ItlBE201::newState(ic(),IEEE80211_S_SCAN,-1);
                }
                return result;
            }
            completed=true;completedGeneration=generation;memcpy(completedPeer,peer,6);
        }
        auto node=ic()->ic_bss;
        if(completed && !pendingKeyInstall && !pendingTransition && !closing && readyFlag &&
           associated && authorized && completedGeneration==transitionGeneration &&
           ic()->ic_state==IEEE80211_S_RUN && node && !memcmp(completedPeer,node->ni_bssid,6) &&
           keyState.same(0,node->ni_pairwise_key.k_key) &&
           node->ni_rsn_supp_state==RNSA_SUPP_PTKDONE &&
           (node->ni_flags&IEEE80211_NODE_TXRXPROT)){
            node->ni_port_valid=1;ieee80211_set_link_state(ic(),LINK_STATE_UP);
        }
        return 0;
    }
    void completeWCLMacRestart(int result,uint64_t generation,ieee80211_state next,bool transitioned){
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
        auto controller=ic();
        if(!controller->ic_wcl_mac_reconfig || !transitioned || next!=IEEE80211_S_SCAN ||
            generation!=transitionGeneration || result==ECANCELED)return;
        if(!controller->ic_event_handler)return;
        if(result || !readyFlag || closing || controller->ic_state!=IEEE80211_S_SCAN ||
            !(controller->ic_if.if_flags&IFF_RUNNING)){
            controller->ic_wcl_mac_reconfig=false;
            controller->ic_event_handler(controller,IEEE80211_EVT_DRIVER_STOPPED,nullptr);
        }else{
            // MAC/link commands have ACKed, SCAN has succeeded, and the
            // dispatcher is no longer transitioning. Existing WCL consumes
            // the reconfiguration flag and resumes its one deferred join.
            controller->ic_event_handler(controller,IEEE80211_EVT_DRIVER_READY,nullptr);
        }
#endif
    }
    static void runTransition(OSObject *owner,IOTimerEventSource*){
        auto self=static_cast<ItlBE201*>(owner)->state;
        if(!self || self->transitioning || self->closing)return;
        self->transitioning=true;
        self->executingGeneration=self->transitionGeneration;
        BE201Log::append("BE201-AIRPORT transition from=%u requested=%u generation=%llu\n",unsigned(self->ic()->ic_state),unsigned(self->desired),self->transitionGeneration);
        ieee80211_state next=self->desired;int argument=self->desiredArgument;int result=0;
        self->executingState=next;self->executingArgument=argument;
        // Snapshot pending work BEFORE any commandSleep releases the gate.
        // A newer association request must not be consumed by this old task.
        const bool transition=self->pendingTransition;self->pendingTransition=false;
        const uint64_t generation=self->executingGeneration;
        const bool background=self->pendingBackground;self->pendingBackground=false;
        unsigned removals=self->pendingKeyDelete;self->pendingKeyDelete=0;
        const bool reset=transition && self->contextDirty &&
            (next==IEEE80211_S_SCAN || next==IEEE80211_S_AUTH);
        // A verified firmware reset removes all old keys. Do not let a failed
        // redundant old-key removal prevent the requested AP change.
        if(reset)removals=0;
        for(unsigned i=0;i<5 && !result;++i)if(removals&(1U<<i)){
            if(generation!=self->transitionGeneration){result=ECANCELED;break;}
            ieee80211_key key{};key.k_cipher=IEEE80211_CIPHER_CCMP;
            if(i){key.k_id=i-1;key.k_flags=IEEE80211_KEY_GROUP;}
            result=self->keys.remove(&key);if(!result)self->keyState.remove(i);
            BE201Log::append("BE201-AIRPORT key delete slot=%u result=%d state=%u\n",i,result,unsigned(self->ic()->ic_state));
        }
        if(!result && generation!=self->transitionGeneration)result=ECANCELED;
        if(!result && transition)result=self->transition(next,argument);
        if(!result && generation==self->transitionGeneration)result=self->processPendingKeys();
        if(!result && generation==self->transitionGeneration && self->ic()->ic_state==IEEE80211_S_RUN &&
           (self->rxBAStart || self->rxBAStop))self->processRxBA();
        if(!result && generation==self->transitionGeneration)self->processLinkParameters();
        if(!result && !transition && background && generation==self->transitionGeneration)result=self->startScan();
        if(background && transition && next!=IEEE80211_S_SCAN && next!=IEEE80211_S_AUTH)
            self->pendingBackground=true;
        self->transitioning=false;
        self->completeWCLMacRestart(result,generation,next,transition);
        self->publish();
        self->gate()->commandWakeup(&self->transitioning);
        if(result && result!=ECANCELED){self->failure=result;self->publish();self->publishLog();BE201Log::append("BE201-AIRPORT state %u failed: %d\n",unsigned(next),result);self->publishLog();IOLog("BE201 Airport state %u failed: %d\n",unsigned(next),result);}
        if(self->pendingKeyInstall || self->pendingKeyDelete || self->pendingBackground || self->pendingTransition || self->rxBAStart || self->rxBAStop || generation!=self->transitionGeneration)
            self->transitionTimer->setTimeoutMS(0);
    }
    void resumeOutput(){
        auto ifp=&ic()->ic_ac.ac_if;
        ifq_clr_oactive(&ifp->if_snd);
        drain();
#ifdef __PRIVATE_SPI__
        // outputStart returns NoResources on backpressure. Draining the BSD
        // queue alone does not restart Apple's stopped output thread.
        if((ifp->if_flags&IFF_RUNNING) && !ifq_is_oactive(&ifp->if_snd) && ifp->iface)
            ifp->iface->signalOutputThread();
#endif
    }
    void drain(){
        auto ifp=&ic()->ic_ac.ac_if;if(!(ifp->if_flags&IFF_RUNNING))return;
        for(unsigned n=0;n<64;++n){
            IOInterruptState saved=IOSimpleLockLockDisableInterrupt(txLock);
            bool full=management.queued()==management.Capacity || data.queued()==data.Capacity;
            IOSimpleLockUnlockEnableInterrupt(txLock,saved);
            if(full){ifq_set_oactive(&ifp->if_snd);break;}
            mbuf_t packet=mq_dequeue(&ic()->ic_mgtq);bool mgmt=packet!=nullptr;
            ieee80211_node *node=nullptr;
            if(mgmt)node=reinterpret_cast<ieee80211_node*>(mbuf_pkthdr_rcvif(packet));
            else{
                if(ic()->ic_state!=IEEE80211_S_RUN || (ic()->ic_xflags&IEEE80211_F_TX_MGMT_ONLY))break;
                packet=ifq_dequeue(&ifp->if_snd);if(!packet)break;
                if(mbuf_len(packet)<sizeof(ether_header) && mbuf_pullup(&packet,sizeof(ether_header))!=0){
                    if(ifp->netStat)++ifp->netStat->outputErrors;continue;}
                packet=ieee80211_encap(ifp,packet,&node);if(!packet){if(ifp->netStat)++ifp->netStat->outputErrors;continue;}
            }
            unsigned bytes=unsigned(mbuf_pkthdr_len(packet));bool valid=bytes>=24 && bytes<=sizeof(frameWorkspace.data);
            if(valid)valid=mbuf_copydata(packet,0,bytes,frameWorkspace.data)==0;
            // The native data queue is TID0. Match negotiated WMM without enabling BA.
            if(valid && !mgmt && htNormalQoS && htEnabled && bss.ht.enabled && authorized && node &&
               (node->ni_flags&IEEE80211_NODE_QOS) &&
               be201NormalQoS(frameWorkspace.data,bytes,sizeof(frameWorkspace.data),node->ni_qos_txseqs[0])){
                node->ni_qos_txseqs[0]=(node->ni_qos_txseqs[0]+1)&0xfff;++txNormalQoS;
            }
            if(valid && mgmt && bytes>=26){
                unsigned subtype=frameWorkspace.data[0]&0xfc;
                if(subtype==0xc0 || subtype==0xa0){
                    if(subtype==0xc0)++localDeauths;else ++localDisassocs;
                    lastLocalDisconnectReason=be201::le16(frameWorkspace.data+24);
                    BE201Log::append("BE201-AIRPORT local disconnect subtype=0x%x reason=%u state=%u dst=%02x:%02x:%02x:%02x:%02x:%02x\n",subtype,lastLocalDisconnectReason,unsigned(ic()->ic_state),frameWorkspace.data[4],frameWorkspace.data[5],frameWorkspace.data[6],frameWorkspace.data[7],frameWorkspace.data[8],frameWorkspace.data[9]);publishLog();
                }
            }
            bool keyKnown=false;
            bool hardwareKey=valid && (frameWorkspace.data[1]&0x40);
            if(hardwareKey){auto key=node?ieee80211_get_txkey(ic(),reinterpret_cast<ieee80211_frame*>(frameWorkspace.data),node):nullptr;
                valid=key && key->k_cipher==IEEE80211_CIPHER_CCMP && key->k_len==16;
                if(valid){keyKnown=keyState.same(0,key->k_key);if(key->k_tsc>=(1ULL<<48)-1)valid=false;else{++key->k_tsc;keyState.observe(0,key->k_tsc,key->k_rsc);}}
            }
            if(valid && !mgmt)txAudit.record(frameWorkspace.data,bytes,ic()->ic_myaddr,
                bss.local,bss.peer,keyKnown,authorized,node && (node->ni_flags&IEEE80211_NODE_QOS),bss.ht.enabled);
            be201_airport::TxLayout layout;
            if(valid)valid=be201_airport::txCommand(validationWorkspace,sizeof(validationWorkspace),frameWorkspace.data,bytes,1,0,hardwareKey,authorized,layout);
            bool controlFrame=false;
            if(valid && !mgmt && bytes>=layout.headerBytes+12){
                auto body=frameWorkspace.data+layout.headerBytes;const uint8_t snap[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};
                if(!memcmp(body,snap,8)){controlFrame=true;++eapolTx;unsigned keyInfo=(body[9]==3 && bytes>=layout.headerBytes+15)?(unsigned(body[13])<<8|body[14]):0;
                    BE201Log::append("BE201-AIRPORT EAPOL TX type=%u key_info=0x%x bytes=%u state=%u\n",body[9],keyInfo,bytes,unsigned(ic()->ic_state));}
            }
            if(valid){saved=IOSimpleLockLockDisableInterrupt(txLock);
                valid=(mgmt||controlFrame?management:data).submit(frameWorkspace.data,bytes,hardwareKey,authorized,controlFrame)==be201_airport::TxQueue::Accepted;
                IOSimpleLockUnlockEnableInterrupt(txLock,saved);}
            mbuf_freem(packet);if(node)ieee80211_release_node(ic(),node);
            if(valid){++txFrames;if(hardwareKey)++txProtected;if(controlFrame){++eapolPeerQueued;++eapolFallbackQueued;}}
            if(ifp->netStat){if(valid)++ifp->netStat->outputPackets;else ++ifp->netStat->outputErrors;}
        }
    }
    int queueEapol(mbuf_t packet){
        if(!packet)return EINVAL;
        auto ifp=&ic()->ic_ac.ac_if;
        if(closing || !readyFlag || !(ifp->if_flags&IFF_RUNNING)){
            mbuf_freem(packet);return ENXIO;
        }
        if(mbuf_len(packet)<sizeof(ether_header) && mbuf_pullup(&packet,sizeof(ether_header))!=0)return EINVAL;
        ether_header ethernet{};
        if(mbuf_copydata(packet,0,sizeof(ethernet),&ethernet)!=0 || ethernet.ether_type!=htons(ETHERTYPE_PAE)){
            mbuf_freem(packet);return EINVAL;
        }
        ieee80211_node *node=nullptr;
        packet=ieee80211_encap(ifp,packet,&node);
        if(!packet)return EINVAL;
        unsigned bytes=unsigned(mbuf_pkthdr_len(packet));
        bool valid=bytes>=32 && bytes<=sizeof(frameWorkspace.data);
        if(valid)valid=mbuf_copydata(packet,0,bytes,frameWorkspace.data)==0;
        bool hardwareKey=valid && (frameWorkspace.data[1]&0x40);
        if(hardwareKey){
            auto key=node?ieee80211_get_txkey(ic(),reinterpret_cast<ieee80211_frame*>(frameWorkspace.data),node):nullptr;
            valid=key && key->k_cipher==IEEE80211_CIPHER_CCMP && key->k_len==16 && key->k_tsc<(1ULL<<48)-1;
            if(valid){++key->k_tsc;keyState.observe(0,key->k_tsc,key->k_rsc);}
        }
        be201_airport::TxLayout layout;
        if(valid)valid=be201_airport::txCommand(validationWorkspace,sizeof(validationWorkspace),frameWorkspace.data,bytes,1,0,hardwareKey,authorized,layout,true);
        if(valid){
            IOInterruptState saved=IOSimpleLockLockDisableInterrupt(txLock);
            valid=management.submit(frameWorkspace.data,bytes,hardwareKey,authorized,true)==be201_airport::TxQueue::Accepted;
            IOSimpleLockUnlockEnableInterrupt(txLock,saved);
        }
        unsigned keyInfo=valid && bytes>=39?(unsigned(frameWorkspace.data[37])<<8|frameWorkspace.data[38]):0;
        mbuf_freem(packet);if(node)ieee80211_release_node(ic(),node);
        if(valid){++eapolTx;++eapolPeerQueued;++txFrames;if(hardwareKey)++txProtected;}
        else ++eapolPeerFailed;
        if(ifp->netStat){if(valid)++ifp->netStat->outputPackets;else ++ifp->netStat->outputErrors;}
        BE201Log::append("BE201-EAPOL peer queued=%u key_info=0x%x bytes=%u protected=%u result=%u\n",eapolPeerQueued,keyInfo,bytes,hardwareKey,valid);
        publish();publishLog();return valid?0:ENOBUFS;
    }
};

bool ItlBE201::match(IOPCIDevice *device){return device && device->configRead16(kIOPCIConfigVendorID)==0x8086 &&
    device->configRead16(kIOPCIConfigDeviceID)==0xa840 && device->configRead16(kIOPCIConfigSubSystemVendorID)==0x8086 &&
    device->configRead16(kIOPCIConfigSubSystemID)==0x40e0;}
bool ItlBE201::attach(IOPCIDevice *device){
    if(state || !match(device))return false;
    state=new State(this);if(!state)return false;state->pci=device;device->retain();
    state->txLock=IOSimpleLockAlloc();if(!state->txLock || !BE201Log::init())return false;
    if(!state->commands.bind(getMainCommandGate()) || !state->keys.bind(&state->commands,BE201AirportCommandBridge::exchange,1) ||
        !state->worker.bind(this,getMainCommandGate(),State::run))return false;
    state->workerBound=true;
    state->deferred=getController()->getProperty("BE201DeferFirmware")==kOSBooleanTrue;
    state->vhtRequested=getController()->getProperty("BE201VHT80Enabled")==kOSBooleanTrue;
    if(state->deferred){
        auto bootstrap=OSDynamicCast(OSData,getController()->getProperty("BE201BootstrapMAC"));
        if(!bootstrap || bootstrap->getLength()!=6)return false;
        auto address=static_cast<const uint8_t*>(bootstrap->getBytesNoCopy());unsigned nonzero=0;for(unsigned i=0;i<6;++i)nonzero|=address[i];
        if(!nonzero || (address[0]&1))return false;
        memcpy(com.ic_myaddr,address,6);
        for(unsigned channel=1;channel<=13;++channel){com.ic_channels[channel].ic_freq=ieee80211_ieee2mhz(channel,IEEE80211_CHAN_2GHZ);com.ic_channels[channel].ic_flags=IEEE80211_CHAN_2GHZ|IEEE80211_CHAN_CCK|IEEE80211_CHAN_OFDM|IEEE80211_CHAN_DYN;}
    }
    auto ifp=&com.ic_ac.ac_if;
    com.ic_phytype=IEEE80211_T_OFDM;com.ic_opmode=IEEE80211_M_STA;com.ic_state=IEEE80211_S_INIT;
    com.ic_caps=IEEE80211_C_QOS|IEEE80211_C_RSN|IEEE80211_C_SCANALL|IEEE80211_C_SHSLOT|IEEE80211_C_SHPREAMBLE;
    com.ic_sup_rates[IEEE80211_MODE_11A]=ieee80211_std_rateset_11a;
    com.ic_sup_rates[IEEE80211_MODE_11B]=ieee80211_std_rateset_11b;com.ic_sup_rates[IEEE80211_MODE_11G]=ieee80211_std_rateset_11g;
    com.ic_max_rssi=100;ifp->if_softc=this;ifp->if_flags=IFF_BROADCAST|IFF_SIMPLEX|IFF_MULTICAST;
    strlcpy(ifp->if_xname,"be201",IFNAMSIZ);ifp->if_start=startOutput;ifp->if_watchdog=watchdog;ifp->if_ioctl=ioctl;
    com.ic_ampdu_rx_start=[](ieee80211com *ic,ieee80211_node *node,uint8_t tid)->int{
        auto self=static_cast<ItlBE201*>(ic->ic_softc);return self->state?self->state->beginRxBA(node,tid):ENXIO;
    };
    com.ic_ampdu_rx_stop=[](ieee80211com *ic,ieee80211_node*,uint8_t tid){
        auto self=static_cast<ItlBE201*>(ic->ic_softc);if(self->state)self->state->endRxBA(tid);
    };
    com.ic_ampdu_tx_start=[](ieee80211com*,ieee80211_node*,uint8_t)->int{return EOPNOTSUPP;};
    if_attach(ifp);ieee80211_ifattach(ifp,getController());state->attached=true;
    com.ic_send_eapol=sendEapol;state->stackNewState=com.ic_newstate;com.ic_newstate=newState;com.ic_set_key=setKey;com.ic_delete_key=deleteKey;com.ic_bgscan_start=backgroundScan;
    state->transitionTimer=IOTimerEventSource::timerEventSource(this,State::runTransition);
    if(!state->transitionTimer || getMainWorkLoop()->addEventSource(state->transitionTimer)!=kIOReturnSuccess)return false;
    IOReturn status=state->deferred ? kIOReturnSuccess : getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto self=static_cast<ItlBE201*>(argument);auto state=self->state;
        return state->boot()?kIOReturnError:kIOReturnSuccess;
    },this);
    if(status!=kIOReturnSuccess){disable(nullptr);return false;}
    if(!state->deferred)state->configureChannels();
    com.ic_ibss_chan=&com.ic_channels[1];ieee80211_channel_init(ifp);if_setlladdr(ifp,com.ic_myaddr);ieee80211_media_init(ifp);
    state->publish();IOLog("BE201-AIRPORT attach firmware_deferred=%u; no firmware/DMA/IRQ startup until manual request\n",state->deferred);
    return true;
}
int ItlBE201::newState(ieee80211com *ic,ieee80211_state next,int argument){
    auto self=static_cast<ItlBE201*>(ic->ic_softc);
    if(!self->state || self->state->closing ||
        (!self->state->readyFlag && !self->state->transitioning))return ENXIO;
    // Preserve a new AP choice received while an old transition temporarily
    // resets firmware. Its queued generation runs after the verified restart.
    if((self->state->pendingTransition && self->state->desired==next && self->state->desiredArgument==argument) ||
        (self->state->transitioning && !self->state->pendingTransition && self->state->executingState==next && self->state->executingArgument==argument))return 0;
    if(next==IEEE80211_S_SCAN && (self->state->preparingScan || self->state->scanning ||
        (self->state->pendingTransition && self->state->desired==IEEE80211_S_SCAN)))return 0;
    if(next!=IEEE80211_S_RUN)self->state->clearPendingKeys();
    self->state->desired=next;self->state->desiredArgument=argument;self->state->pendingTransition=true;
    ++self->state->transitionGeneration;self->state->transitionTimer->setTimeoutMS(0);return 0;
}
int ItlBE201::setKey(ieee80211com *ic,ieee80211_node *,ieee80211_key *key){
    auto self=static_cast<ItlBE201*>(ic->ic_softc);
    if(!self->state || self->state->closing || (!self->state->associated &&
       !(self->state->receiving && self->state->connectingForKey())))return ENXIO;
    if(!key || key->k_cipher!=IEEE80211_CIPHER_CCMP || key->k_len!=16 || key->k_id>3 ||
        (key->k_flags&(IEEE80211_KEY_IGTK|IEEE80211_KEY_SWCRYPTO)))return EOPNOTSUPP;
    if(!(key->k_flags&IEEE80211_KEY_GROUP) && key->k_id)return EINVAL;
    unsigned index=(key->k_flags&IEEE80211_KEY_GROUP)?key->k_id+1:0;
    if(self->state->receiving)return self->state->deferKey(key,index);
    self->state->pendingKeyDelete&=~(1U<<index);
    if(self->state->keyState.same(index,key->k_key)){
        self->state->keyState.restore(index,key->k_tsc,key->k_rsc);
        return (key->k_flags&IEEE80211_KEY_GROUP) && !self->state->authorized ? self->state->authorize() : 0;
    }
    BE201Log::append("BE201-AIRPORT key install group=%u id=%u cipher=%u associated=%u\n",unsigned(bool(key->k_flags&IEEE80211_KEY_GROUP)),unsigned(key->k_id),unsigned(key->k_cipher),self->state->associated);
    int result=self->state->keys.install(key);
    BE201Log::append("BE201-AIRPORT key install result=%d group=%u id=%u\n",result,unsigned(bool(key->k_flags&IEEE80211_KEY_GROUP)),unsigned(key->k_id));
    if(!result)++self->state->keyInstalls;
    if(!result)self->state->keyState.remember(index,key->k_key,key->k_tsc,key->k_rsc);
    if(!result && (key->k_flags&IEEE80211_KEY_GROUP) && !self->state->authorized)result=self->state->authorize();
    if(result){self->state->failure=result;self->state->publish();self->state->publishLog();}
    return result;
}
void ItlBE201::deleteKey(ieee80211com *ic,ieee80211_node *,ieee80211_key *key){
    auto self=static_cast<ItlBE201*>(ic->ic_softc);if(!self->state || !key || key->k_cipher!=IEEE80211_CIPHER_CCMP || key->k_id>3)return;
    unsigned index=(key->k_flags&IEEE80211_KEY_GROUP)?key->k_id+1:0;
    if(self->state->installingSlot==index &&
       !memcmp(self->state->installingKey.k_key,key->k_key,16)){
        // Firmware may be processing the value-owned key while the gate is
        // released. Abort this association; its reset removes that key and
        // generation validation prevents the old completion opening the port.
        ItlBE201::newState(ic,IEEE80211_S_SCAN,-1);
    }
    if((self->state->pendingKeyInstall&(1U<<index)) &&
       !memcmp(self->state->pendingKeys[index].k_key,key->k_key,16)){
        self->state->clearPendingKeys();
    }
    if(self->state->readyFlag && self->state->keyState.same(index,key->k_key)){
        self->state->pendingKeyDelete|=1U<<index;self->state->transitionTimer->setTimeoutMS(0);
    }
}
int ItlBE201::sendEapol(ieee80211com *ic,mbuf_t packet){
    auto self=static_cast<ItlBE201*>(ic->ic_softc);
    if(!self->state){if(packet)mbuf_freem(packet);return ENXIO;}
    struct Request{State *state;mbuf_t packet;int result=ENXIO;bool consumed=false;} request{self->state,packet};
    self->getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto r=static_cast<Request*>(argument);r->consumed=true;r->result=r->state->queueEapol(r->packet);return kIOReturnSuccess;
    },&request);
    if(!request.consumed && packet)mbuf_freem(packet);
    return request.result;
}
void ItlBE201::startOutput(struct _ifnet *ifp){
    auto self=static_cast<ItlBE201*>(ifp->if_softc);if(!self->state)return;
    self->getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        static_cast<ItlBE201*>(argument)->state->drain();return kIOReturnSuccess;
    },self);
}
void ItlBE201::watchdog(struct _ifnet *ifp){
    auto self=static_cast<ItlBE201*>(ifp->if_softc);if(!self->state)return;
    self->getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto self=static_cast<ItlBE201*>(argument);if(!self->state->closing)ieee80211_watchdog(&self->com.ic_ac.ac_if);
        uint64_t trafficStamp,trafficNow;clock_get_uptime(&trafficStamp);absolutetime_to_nanoseconds(trafficStamp,&trafficNow);
        self->state->scanTraffic.sample(trafficNow,self->state->rxDataBytes,self->state->txFrames);
        self->state->pollLinkParameters(trafficNow);
        if(self->state->reorderTrialDeadline){
            uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
            if(now>=self->state->reorderTrialDeadline)self->state->applyFirmwareReorder(false);
        }
        if(self->state->surveyDeadline){
            uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
            if(now>=self->state->surveyDeadline){self->state->survey.stop();self->state->surveyDeadline=0;}
        }
        if(self->state->htTrialDeadline){
            uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
            if(now>=self->state->htTrialDeadline){
                const bool widthTrial=self->state->width40Enabled;
                IOReturn result=widthTrial?self->setWidthMode(false):self->setHTMode(false);
                if(result==kIOReturnSuccess){BE201Log::append("BE201-AIRPORT trial timed out; returning to %s\n",widthTrial?"HT20":"legacy");self->state->publishLog();}
            }
        }
        self->state->publish();return kIOReturnSuccess;
    },self);
}
int ItlBE201::ioctl(struct _ifnet *ifp,u_long cmd,caddr_t argument){return ieee80211_ioctl(ifp,cmd,argument);}
int ItlBE201::backgroundScan(ieee80211com *ic){
    auto self=static_cast<ItlBE201*>(ic->ic_softc);if(!self->state || !self->state->readyFlag)return ENXIO;
    auto state=self->state;
    bool cache=(ic->ic_flags&IEEE80211_F_DISABLE_BG_AUTO_CONNECT)!=0;
    if(cache)++state->cacheScanRequests;else ++state->roamScanRequests;
    uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
    // EBUSY leaves F_BGSCAN clear; Airport's existing completion callback
    // returns cached results. Never defer genuine roaming or weak-link scans.
    // 2026-12-03: a scan macOS asked for by name (Instant Hotspot's hidden iPhone hotspot) can't be answered from the
    // cache: run it, or airportd gets Busy on every try and gives up ("Failed to scan for hotspot network").
    const bool directed=ic->ic_wcl_scan_requested && ic->ic_wcl_scan_active && ic->ic_wcl_scan_ssid_length;
    if(directed && cache)++state->directedCacheBypass;
    if(!directed && !state->survey.enabled && cache && state->associated && state->authorized && ic->ic_state==IEEE80211_S_RUN &&
       ic->ic_bss && ic->ic_node_checkrssi(ic,ic->ic_bss) && state->lastScanCompletedNs &&
       now>=state->lastScanCompletedNs){
        const uint64_t age=now-state->lastScanCompletedNs;
        const bool traffic=age>=30000000000ULL && age<60000000000ULL && state->scanTraffic.busy(now);
        if(age<30000000000ULL || traffic){
            if(traffic)++state->trafficScanDeferred;
            ++state->cacheScanReused;state->publish();return EBUSY;
        }
    }
    state->pendingBackground=true;state->transitionTimer->setTimeoutMS(0);return 0;
}
UInt32 ItlBE201::supportedFeatures(){return kIONetworkFeatureMultiPages;}
void ItlBE201::clearScanningFlags(){if(state)state->scanning=false;}
int ItlBE201::restartScanForJoin(){return state?state->abortScanForJoin():-1;}
IOReturn ItlBE201::setHTMode(bool enabled){
    if(!state || !state->readyFlag || state->closing)return kIOReturnNotReady;
    struct Change{ItlBE201 *self;bool enabled;} change{this,enabled};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto change=static_cast<Change*>(argument);auto self=change->self;auto state=self->state;
        if(state->transitioning || state->scanning || state->pendingTransition)return kIOReturnBusy;
        if(state->htEnabled==change->enabled)return kIOReturnSuccess;
        state->htEnabled=change->enabled;if(!change->enabled){state->width40Enabled=false;state->releaseWidthPeer();}state->configureChannels();
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
        state->htTrialDeadline=change->enabled?now+60000000000ULL:0;
        state->publish();return newState(&self->com,IEEE80211_S_SCAN,-1)?kIOReturnError:kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::confirmHTMode(){
    if(!state)return kIOReturnNotReady;
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto state=static_cast<ItlBE201*>(argument)->state;
        if(!state->htEnabled || !state->authorized || !state->bss.ht.enabled)return kIOReturnNotReady;
        state->htTrialDeadline=0;state->publish();return kIOReturnSuccess;
    },this);
}
unsigned ItlBE201::getDataRateHalfMbps(){return state?state->lastDataRate:0;}
int ItlBE201::getTxNSS(){return state?int(state->lastTxNSS):1;}
IOReturn ItlBE201::setScanSurvey(unsigned value){
    if(!state || !state->readyFlag || state->closing)return kIOReturnNotReady;
    struct Request{ItlBE201*self;unsigned value;} request{this,value};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto r=static_cast<Request*>(argument);auto s=r->self->state;auto ic=&r->self->com;
        if(!r->value){s->survey.stop();s->surveyDeadline=0;s->publish();return kIOReturnSuccess;}
        unsigned ch=r->value&255;bool longer=bool(r->value&256);
        if(r->value>511 || (longer && ch==255) || !ch ||
           (ch!=255 && !(be201_airport::nvmLegacyProfile(s->nvm,sizeof(s->nvm),ch)&1)))return kIOReturnBadArgument;
        if(!s->associated || !s->authorized || s->transitioning || s->scanning || s->pendingTransition ||
           (ic->ic_flags&IEEE80211_F_BGSCAN) || s->width40Enabled)return kIOReturnBusy;
        s->survey.reset(ch==255?0:ch,longer);
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);s->surveyDeadline=now+30000000000ULL;
        ieee80211_begin_cache_bgscan(&ic->ic_ac.ac_if);
        if(!s->pendingBackground && !s->scanning){s->survey.stop();s->surveyDeadline=0;s->publish();return kIOReturnBusy;}
        s->publish();return kIOReturnSuccess;
    },&request);
}
IOReturn ItlBE201::setWidthMode(bool enabled){
    if(!state || !state->readyFlag || state->closing)return kIOReturnNotReady;
    struct Change{ItlBE201 *self;bool enabled;} change{this,enabled};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto c=static_cast<Change*>(argument);auto self=c->self;auto s=self->state;
        if(s->transitioning || s->scanning || s->pendingTransition)return kIOReturnBusy;
        // The existing width20 recovery command also cancels VHT for this boot.
        // No new control permission is needed to restore the known HT20 mode.
        if(!c->enabled && s->vhtRequested){
            s->vhtRequested=s->vhtPeerEligible=false;s->width40Enabled=false;s->htTrialDeadline=0;s->releaseWidthPeer();
            s->configureChannels();s->publish();return newState(&self->com,IEEE80211_S_SCAN,-1)?kIOReturnError:kIOReturnSuccess;
        }
        if(c->enabled && s->vhtRequested)return kIOReturnUnsupported;
        if(s->width40Enabled==c->enabled){
            // AUTH may already have cancelled HT40 after selecting 2.4 GHz.
            // An explicit width20 restore must still cancel the old deadline.
            if(!c->enabled){s->htTrialDeadline=0;s->releaseWidthPeer();s->publish();}
            return kIOReturnSuccess;
        }
        if(c->enabled && (!s->htEnabled || !s->associated || !s->authorized ||
           !be201_airport::nvm40Offset(s->nvm,sizeof(s->nvm),s->bss.channel)))return kIOReturnUnsupported;
        if(c->enabled){
            bool pinned=bool(self->com.ic_flags&IEEE80211_F_DESBSSID);
            if(!s->widthPeer.arm(pinned,self->com.ic_des_bssid,s->bss.peer))return kIOReturnBusy;
            self->com.ic_flags|=IEEE80211_F_DESBSSID;
        }else s->releaseWidthPeer();
        s->width40Enabled=c->enabled;s->configureChannels();
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
        s->htTrialDeadline=c->enabled?now+60000000000ULL:0;
        s->publish();return newState(&self->com,IEEE80211_S_SCAN,-1)?kIOReturnError:kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::setReceiveAggregation(bool enabled){
    if(!state)return kIOReturnNotReady;
    struct Change{State *state;bool enabled;} change{state,enabled};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto c=static_cast<Change*>(argument);auto s=c->state;
        if(s->htEnabled || s->transitioning || s->rxBAStart || s->rxBAStop)return kIOReturnBusy;
        for(unsigned i=0;i<16;++i)if(s->rxBAIds[i])return kIOReturnBusy;
        s->rxBAEnabled=c->enabled;s->configureChannels();s->publish();return kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::setLinkLegacyTrial(bool enabled){
    if(!state || !state->readyFlag || state->closing)return kIOReturnNotReady;
    struct Change{State *s;bool enabled;} change{state,enabled};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto c=static_cast<Change*>(argument);auto s=c->s;
        if(c->enabled && (!s->associated || !s->authorized || s->ic()->ic_state!=IEEE80211_S_RUN ||
           s->transitioning || s->scanning || s->pendingTransition || s->pendingBackground ||
           s->width40Enabled || s->linkLastResult))return kIOReturnBusy;
        if(s->linkLegacyTrial==c->enabled)return kIOReturnSuccess;
        uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
        s->linkLegacyTrial=c->enabled;s->linkTrialDeadline=c->enabled?now+60000000000ULL:0;
        // Coalesce with AP updates on the existing firmware transition worker.
        s->pollLinkParameters(now);s->publish();return kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::setFirmwareReorder(bool enabled){
    if(!state || !state->readyFlag || state->closing)return kIOReturnNotReady;
    struct Change{State *s;bool enabled;} change{state,enabled};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto c=static_cast<Change*>(argument);auto s=c->s;
        if(c->enabled && (!s->associated || !s->authorized || s->transitioning || s->scanning ||
           s->pendingTransition || s->width40Enabled || !s->rxBAEnabled))return kIOReturnBusy;
        s->applyFirmwareReorder(c->enabled);
        if(c->enabled){
            uint64_t stamp,now;clock_get_uptime(&stamp);absolutetime_to_nanoseconds(stamp,&now);
            s->reorderTrialDeadline=now+60000000000ULL;
        }
        s->publish();return kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::setTransmitTest(unsigned value){
    if(!state || (value!=1 && value!=4 && value!=32 && value!=100 && value!=101))return kIOReturnBadArgument;
    struct Change{State *state;unsigned value;} change{state,value};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto c=static_cast<Change*>(argument);auto s=c->state;
        if(c->value>=100){s->htNormalQoS=c->value==101;}
        else{IOInterruptState saved=IOSimpleLockLockDisableInterrupt(s->txLock);s->txWindow=c->value;IOSimpleLockUnlockEnableInterrupt(s->txLock,saved);}
        s->publish();return kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::setReceiveBatchLimit(unsigned limit){
    if(!state || (limit!=1 && limit!=32))return kIOReturnBadArgument;
    struct Change {State *state;unsigned limit;} change{state,limit};
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto change=static_cast<Change*>(argument);change->state->deliverReceiveBatch();
        change->state->rxBatchLimit=change->limit;change->state->publish();return kIOReturnSuccess;
    },&change);
}
IOReturn ItlBE201::enable(IONetworkInterface *){
    if(!state || !state->workerBound)return kIOReturnNotReady;
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto self=static_cast<ItlBE201*>(argument);auto state=self->state;
        ++state->enableCalls;state->publish();
        if(state->deferred && !state->manualStartAllowed){state->publish();return kIOReturnSuccess;}
        if(!state->readyFlag){
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
            // Reject changed-address requests while commandSleep lets the
            // bootstrap callbacks use this same gate.
            self->com.ic_if.if_flags|=IFF_UP;
#endif
            int result=state->boot();if(result)return kIOReturnError;
        }
        state->closing=false;
        IOInterruptState saved=IOSimpleLockLockDisableInterrupt(state->txLock);state->management.start();state->data.start();IOSimpleLockUnlockEnableInterrupt(state->txLock,saved);
        self->com.ic_ac.ac_if.if_flags|=IFF_UP|IFF_RUNNING;ieee80211_begin_scan(&self->com.ic_ac.ac_if);
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
        // Like iwx_init: tell WCL the driver is available. Without it WCLSystemStateManager
        // stays in its initial deferred state, never sends the FW-load notification, and
        // never loads the hardware MAC (joins keeping it fail SET_MAC_ADDRESS with 00:00..).
        // A WCL MAC restart reports READY itself from completeWCLMacRestart.
        if(!self->com.ic_wcl_mac_reconfig && self->com.ic_event_handler){
            ++state->wclReadyEvents;state->publish();
            self->com.ic_event_handler(&self->com,IEEE80211_EVT_DRIVER_READY,nullptr);
        }
#endif
        return kIOReturnSuccess;
    },this);
}
IOReturn ItlBE201::startDeferredFirmware(){
    if(!state || !state->deferred)return kIOReturnUnsupported;
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto self=static_cast<ItlBE201*>(argument);
        if(self->state->manualStartAllowed)return self->state->readyFlag?kIOReturnSuccess:kIOReturnBusy;
        self->state->manualStartAllowed=true;self->state->publish();
        IOLog("BE201-AIRPORT manual desktop firmware start requested\n");
        IOReturn result=self->enable(nullptr);
        if(result!=kIOReturnSuccess){self->disable(nullptr);self->state->manualStartAllowed=false;self->state->publish();}
        return result;
    },this);
}
IOReturn ItlBE201::disable(IONetworkInterface *){
    if(!state || !state->workerBound)return kIOReturnSuccess;
    return getMainCommandGate()->runAction([](OSObject*,void *argument,void*,void*,void*)->IOReturn{
        auto self=static_cast<ItlBE201*>(argument);auto state=self->state;
        ++state->disableCalls;state->applyFirmwareReorder(false);state->survey.stop();state->surveyDeadline=0;state->width40Enabled=false;state->htTrialDeadline=0;state->releaseWidthPeer();state->clearRxBA();ml_purge(&state->rxBatch);state->closing=true;state->publish();
        if(state->transitionTimer)state->transitionTimer->cancelTimeout();state->commands.stopAccepting();
        self->com.ic_ac.ac_if.if_flags&=~(IFF_UP|IFF_RUNNING);
        IOInterruptState saved=IOSimpleLockLockDisableInterrupt(state->txLock);state->management.stop();state->data.stop();IOSimpleLockUnlockEnableInterrupt(state->txLock,saved);
        IOReturn result=state->worker.stop();
        if(result!=kIOReturnSuccess)return result;
        AbsoluteTime deadline;clock_interval_to_deadline(3,kSecondScale,reinterpret_cast<uint64_t*>(&deadline));
        while(state->transitioning){int wake=self->getMainCommandGate()->commandSleep(&state->transitioning,deadline,THREAD_UNINT);
            if(wake!=THREAD_AWAKENED && state->transitioning)return kIOReturnTimeout;}
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
        // The old timer was cancelled above. Do not let an old pending SCAN
        // satisfy newState's duplicate check without arming the next boot's
        // transition timer. No transition is running at this point.
        ++state->transitionGeneration;
        state->pendingTransition=state->pendingBackground=false;
        state->desired=state->executingState=IEEE80211_S_INIT;
        state->desiredArgument=state->executingArgument=-1;
#endif
        // attach() calls disable() when the firmware boot fails, before
        // ieee80211_media_init() has created ic_bss: the stack INIT transition
        // would dereference a NULL bss node (panic on a failed hibernate resume).
        if(state->stackNewState && self->com.ic_bss)state->stackNewState(&self->com,IEEE80211_S_INIT,-1);
        state->keyState.reset();state->clearPendingKeys();state->pendingKeyDelete=0;state->associated=state->authorized=false;
#if defined(AIRPORT_WCL) && __IO80211_TARGET == __MAC_26_0
        if(self->com.ic_wcl_mac_reconfig){
            self->com.ic_wcl_mac_reconfig=false;
            if(self->com.ic_event_handler)
                self->com.ic_event_handler(&self->com,IEEE80211_EVT_DRIVER_STOPPED,nullptr);
        }
#endif
        return kIOReturnSuccess;
    },this);
}
void ItlBE201::detach(IOPCIDevice *){
    if(!state)return;if(disable(nullptr)!=kIOReturnSuccess)return;
    if(state->transitionTimer){getMainWorkLoop()->removeEventSource(state->transitionTimer);state->transitionTimer->release();state->transitionTimer=nullptr;}
    if(state->attached){ieee80211_ifdetach(&com.ic_ac.ac_if);state->attached=false;}
}
void ItlBE201::free(){
    if(state){detach(state->pci);
        if(!state->worker.unbind() || !state->commands.unbind())return;
        state->keys.unbind();if(state->txLock)IOSimpleLockFree(state->txLock);
        if(state->pci)state->pci->release();delete state;state=nullptr;
    }
    ItlHalService::free();
}
