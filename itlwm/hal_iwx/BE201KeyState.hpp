// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include "BE201NativeCommands.hpp"
// Gate-owned reinstall guard. Apple replaces the net80211 key structure before
// calling the HAL; retain counters separately so the same key cannot reset PN.
class BE201KeyState {
    struct Entry { bool valid;uint8_t key[16];uint64_t tx,rx[16]; } entries[5]{};
public:
    ~BE201KeyState(){reset();}
    bool same(unsigned index,const uint8_t key[16]) const {
        if(index>=5 || !entries[index].valid || !key)return false;
        unsigned different=0;for(unsigned i=0;i<16;++i)different|=entries[index].key[i]^key[i];
        return !different;
    }
    void observe(unsigned index,uint64_t tx,const uint64_t *rx){
        if(index>=5 || !entries[index].valid || !rx)return;
        auto &entry=entries[index];if(tx>entry.tx)entry.tx=tx;
        for(unsigned i=0;i<16;++i)if(rx[i]>entry.rx[i])entry.rx[i]=rx[i];
    }
    bool remember(unsigned index,const uint8_t key[16],uint64_t tx,const uint64_t *rx){
        if(index>=5 || !key || !rx || tx>>48)return false;
        for(unsigned i=0;i<16;++i)if(rx[i]>>48)return false;
        auto &entry=entries[index];be201_airport::wipe(&entry,sizeof(entry));
        memcpy(entry.key,key,16);entry.valid=true;observe(index,tx,rx);return true;
    }
    void restore(unsigned index,uint64_t &tx,uint64_t *rx){
        if(index>=5 || !entries[index].valid || !rx)return;
        observe(index,tx,rx);tx=entries[index].tx;memcpy(rx,entries[index].rx,sizeof(entries[index].rx));
    }
    void remove(unsigned index){if(index<5)be201_airport::wipe(&entries[index],sizeof(Entry));}
    void reset(){be201_airport::wipe(entries,sizeof(entries));}
};
