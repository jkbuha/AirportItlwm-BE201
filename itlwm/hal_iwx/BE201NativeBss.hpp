// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeCommands.hpp"
#include "BE201Channels.hpp"
#include "BE201HT.hpp"
#include "BE201VHT.hpp"
#include "BE201LinkParameters.hpp"

namespace be201_airport {
// A value copy from the selected net80211 node; never retain the node in a
// firmware worker and never select an AP using lab constants.
struct Bss {
    uint8_t local[6], peer[6];
    unsigned channel, aid, beaconTU, dtimPeriod, legacyRates, basicRates;
    bool shortPreamble, shortSlot;
    Ht20Profile ht{};
    VhtProfile vht{};
    unsigned width()const{return vht.enabled?vht.width:ht.width;}
    unsigned control()const{return vht.enabled?vht.control:ht.control;}
    LinkParameters parameters{};
    bool valid() const {
        unsigned a = 0, b = 0;
        for (unsigned i = 0; i < 6; ++i) { a |= local[i]; b |= peer[i]; }
        return ht.valid() && vht.valid() && (!vht.enabled || (ht.enabled && channel>14)) && (!ht.width || channel>14) && a && b && !(local[0] & 1) && !(peer[0] & 1) &&
            memcmp(local, peer, 6) && legacyChannel(channel) &&
            beaconTU && beaconTU <= 65535 && dtimPeriod <= 255 &&
            legacyRates && !(legacyRates & ~4095U) &&
            (channel<14 || !(legacyRates&15)) &&
            basicRates && !(basicRates & ~legacyRates) && aid <= 2007;
    }
};
inline bool phy(be201_mac::iwl_phy_context_cmd &command, const Bss &bss, bool modify) {
    memset(&command, 0, sizeof(command)); if (!bss.valid()) return false;
    put(&command.action, modify ? 2 : 1, 4);
    put(&command.ci.channel, bss.channel, 4); command.ci.band = bss.channel<14 ? 1 : 0; // legacy 20MHz, native PHY band enum
    command.ci.width=uint8_t(bss.width());command.ci.ctrl_pos=uint8_t(bss.control());
    command.secondary_ctrl_chnl_loc=uint8_t(bss.control()^4);return true;
}
// Record only firmware-acknowledged PHY settings. Authentication starts at
// 20 MHz; association may negotiate a wider context before data is enabled.
struct ProgrammedPhy {
    bool added=false;
    unsigned width=0,control=0;
    template<class Send> int apply(const Bss &bss,bool force,Send send){
        if(!bss.valid())return 22;
        if(!force && added && width==bss.width() && control==bss.control())return 0;
        be201_mac::iwl_phy_context_cmd cmd;
        if(!phy(cmd,bss,added))return 22;
        int result=send(cmd);
        if(!result){added=true;width=bss.width();control=bss.control();}
        return result;
    }
};
inline bool mac(be201_mac::iwl_mac_config_cmd &command, const Bss &bss, bool associated, bool authorized) {
    memset(&command, 0, sizeof(command));
    if (!bss.valid() || (associated && !bss.aid) || (authorized && !associated)) return false;
    put(&command.action, 2, 4); put(&command.mac_type, 5, 4);
    memcpy(command.local_mld_addr, bss.local, 6);
    put(&command.filter_flags, 12, 4); // multicast plus beacons for host net80211 tracking
    put(&command.nic_not_ack_enabled, 1, 4);
    command.client.is_assoc = associated;
    put(&command.client.assoc_id, associated ? bss.aid : 0, 2);
    put(&command.client.data_policy, associated && !authorized ? 1 : 0, 2);
    return true;
}
inline bool link(be201_mac::iwl_link_config_cmd &command, const Bss &bss, bool active, bool associated) {
    memset(&command, 0, sizeof(command));
    if (!bss.valid() || (associated && !bss.aid)) return false;
    put(&command.action, 2, 4); memcpy(command.local_link_addr, bss.local, 6);
    put(&command.active, active, 4);
    put(&command.modify_mask, associated ? 0x1e : active ? 1 : 2, 4);
    put(&command.cck_rates, bss.basicRates & 15, 4);
    put(&command.ofdm_rates, bss.basicRates >> 4, 4);
    put(&command.cck_short_preamble, bss.shortPreamble, 4);
    put(&command.short_slot, bss.shortSlot, 4);
    put(&command.qos_flags, bss.parameters.qosFlags(bss.ht.enabled), 4);
    put(&command.protection_flags,bss.parameters.protection,4);
    put(&command.bi, bss.beaconTU, 4);
    put(&command.dtim_interval, bss.beaconTU * bss.dtimPeriod, 4);
    for (unsigned i = 0; i < 4; ++i) {
        const auto &a=bss.parameters.ac[i];
        if(!a.valid())return false;
        const unsigned fw=LinkParameters::firmwareAc(i);
        put(&command.ac[fw].cw_min,(1U<<a.ecwmin)-1,2);
        put(&command.ac[fw].cw_max,(1U<<a.ecwmax)-1,2);
        command.ac[fw].aifsn=uint8_t(a.aifsn);command.ac[fw].fifos_mask=uint8_t(1U<<fw);
        put(&command.ac[fw].edca_txop,a.txop*32,2);
    }
    return true;
}
inline bool station(be201_mac::iwl_sta_cfg_cmd &command, const Bss &bss, bool associated, bool authorized = false) {
    memset(&command, 0, sizeof(command));
    if (!bss.valid() || (associated && !bss.aid) || (authorized && !associated)) return false;
    put(&command.sta_id, 1, 4); put(&command.link_mask, 1, 4);
    memcpy(command.peer_mld_address, bss.peer, 6); memcpy(command.peer_link_address, bss.peer, 6);
    put(&command.assoc_id, associated ? bss.aid : 0, 4);
    // Linux mld sets firmware MFP until AUTHORIZED, even without negotiated PMF.
    put(&command.mfp, authorized ? 0 : 1, 4);
    if(bss.ht.enabled){
        put(&command.mimo,(bss.vht.enabled?bss.vht.mcs[1]:bss.ht.mcs[1])?1:0,4);
        put(&command.mimo_protection,bss.ht.mimoProtection?1:0,4);
        put(&command.tx_ampdu_max_size,bss.vht.enabled?bss.vht.ampduFactor:bss.ht.ampduFactor,4);
        put(&command.tx_ampdu_spacing,bss.ht.ampduDensity,4);
    }
    // PMF/HE/EHT and block-ack sessions remain unnegotiated.
    return true;
}
}
