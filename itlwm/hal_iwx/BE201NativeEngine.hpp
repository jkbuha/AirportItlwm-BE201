// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
// Bootstrap/MMIO/DMA/reset derived from frozen native-stage44.
// This public snapshot is maintained directly; no private generator is required.
#pragma once
#include "BE201BAResponse.hpp"
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IODMACommand.h>
#include <IOKit/IOMapper.h>
#include <libkern/OSByteOrder.h>
#include <kern/clock.h>
#include "BE201NativeEngineCallbacks.hpp"
#include "BE201BootMac.hpp"
#include "BE201RxService.hpp"
#include "be201_native/be201_wire.hpp"
#include "be201_native/BE201Log.hpp"
#include "be201_native/BE201NativeIRQ.hpp"
#pragma push_macro("XYLog")
#undef XYLog
#define XYLog(...) do { BE201Log::append(__VA_ARGS__);IOLog(__VA_ARGS__); } while(0)
namespace be201_native_engine {
constexpr unsigned RxRingCount=8192,CommandRingCount=128,MaxDramEntries=64;
inline unsigned ringExponent(unsigned count){return 31U-unsigned(__builtin_clz(count));}
inline unsigned commandExponent(unsigned count){return ringExponent(count)-3;}
static_assert(RxRingCount==8192 && CommandRingCount==128,"verified native stage44 ring dimensions");
}
struct be201ImageMapping {
    IOBufferMemoryDescriptor *memory;IODMACommand *command;
    uint64_t address,length;bool prepared;
};
static bool be201PrepareNativeDevice(IOPCIDevice *device)
{
    XYLog("BE201-NATIVE stage1 begin (bounded ROM bootstrap diagnostic)\n");
    uint8_t cap=device->configRead8(0x34)&0xfc;bool visited[256]={};
    for(unsigned n=0;cap>=0x40 && n<48;++n){if(visited[cap])break;visited[cap]=true;
        if(device->configRead8(cap)==1){uint16_t pm=device->configRead16(cap+4);
            if(pm&3){device->configWrite16(cap+4,pm&~3U);IOSleep(20);}break;}
        cap=device->configRead8(cap+1)&0xfc;}
    device->setMemoryEnable(true);
    int type=0;
    device->getInterruptType(0,&type);
    if(device->getInterruptType(1,&type)!=kIOReturnSuccess || !(type&kIOInterruptTypePCIMessaged))return false;
    auto map = device->mapDeviceMemoryWithIndex(0);
    if (!map || map->getLength() < 0x454) {
        XYLog("BE201-NATIVE BAR mapping unavailable\n");
        if (map) map->release();
        return false;
    }
    auto base = reinterpret_cast<volatile uint32_t *>(map->getVirtualAddress());
    auto rd = [base](uint32_t off) -> uint32_t {
        auto value = OSSwapLittleToHostInt32(base[off / 4]);
        OSSynchronizeIO();
        return value;
    };
    auto wr = [base](uint32_t off, uint32_t value) {
        base[off / 4] = OSSwapHostToLittleInt32(value);
        OSSynchronizeIO();
    };
    const uint32_t gp = 0x24, request = 1U << 21, init = 1U << 6;
    const uint32_t status = 1U << 20;
    uint32_t original = rd(gp);
    XYLog("BE201-NATIVE CSR gp=0x%x rev=0x%x rfid=0x%x\n",
          original, rd(0x28), rd(0x9c));
    if (original == 0xffffffff) {
        XYLog("BE201-NATIVE device inaccessible, stop\n");
        map->release();
        return false;
    }
    // Linux iwl_pcie_prepare_card_hw: claim PCI ownership before waking MAC.
    uint32_t hwBefore = rd(0x000);
    if (hwBefore == 0xffffffff || hwBefore == 0xd55555d5) {
        XYLog("BE201-NATIVE stage1 hardware interface unavailable; stop\n");
        map->release(); return false;
    }
    auto setReady = [&]() -> bool {
        wr(0x000, rd(0x000) | 0x00400000); // NIC_READY / PCI_OWN_SEM
        for (unsigned int n = 0; n < 5; ++n) {
            uint32_t value = rd(0x000);
            if (value != 0xffffffff && (value & 0x00400000)) return true;
            IODelay(10);
        }
        return false;
    };
    bool ready = setReady();
    unsigned int retries = 0;
    if (!ready) {
        wr(0x250, rd(0x250) | 0x80000000); // temporarily disable link power management
        IODelay(1000);
        wr(0x000, rd(0x000) | 0x08000000); // PREPARE / WAKE_ME
        // Bound this diagnostic to one150ms preparation attempt.
        while (!ready && retries < 600) {
            IODelay(200);
            ready = setReady();
            ++retries;
        }
    }
    XYLog("BE201-NATIVE stage1 PCI ownership ready=%u retries=%u HWIF_before=0x%x HWIF_after=0x%x\n",
          ready, retries, hwBefore, rd(0x000));
    if (!ready) {
        XYLog("BE201-NATIVE stage1 NIC_READY timeout; ROM-start skipped\n");
        map->release(); return false;
    }
    // Successful native trace: acquire RF ownership BEFORE start_hw reset.
    wr(gp, rd(gp) | init | request);
    unsigned int ownerWait = 0;
    while (!(rd(gp) & status) && ownerWait < 25000) { IODelay(10); ownerWait += 10; }
    if (!(rd(gp) & status)) {
        XYLog("BE201-NATIVE stage1 pre-reset MAC access timeout; skip ROM\n");
        wr(gp, rd(gp) & ~request); map->release(); return false;
    }
    wr(0x448, 0xd03030 | (3U << 24));
    uint32_t earlyOwner = rd(0x450);
    if (earlyOwner == 0xffffffff || earlyOwner == 0x0badcafe) {
        XYLog("BE201-NATIVE stage1 pre-reset owner register invalid; skip ROM\n");
        wr(gp, rd(gp) & ~request); map->release(); return false;
    }
    wr(0x444, 0xd03030 | (3U << 24)); wr(0x44c, earlyOwner | 0x80000000);
    auto readIdentity = [&](uint32_t address) -> uint32_t {wr(0x448,(address&0xffffff)|(3U<<24));return rd(0x450);};
    uint32_t nativeCrf = readIdentity(0xa2b800);
    unsigned identityWait=0;
    while ((nativeCrf==0||nativeCrf==0xffffffff||nativeCrf==0x0badcafe) && identityWait<10000) {
        IODelay(50);identityWait+=50;nativeCrf=readIdentity(0xa2b800);
    }
    uint32_t nativeCnv = readIdentity(0xa200b0), nativeWfpm = readIdentity(0xd03098);
    XYLog("BE201-NATIVE stage7 pre-reset identity CRF=0x%x CNVI=0x%x WFPM=0x%x waited_us=%u\n",nativeCrf,nativeCnv,nativeWfpm,identityWait);
    if(nativeCrf!=0x2001910||nativeCnv!=0x1080900||nativeWfpm!=0x80005b20){
        XYLog("BE201-NATIVE stage7 pre-reset identity rejected; no ROM start\n");wr(gp,rd(gp)&~request);map->release();return false;
    }
    wr(gp, rd(gp) & ~request);
    XYLog("BE201-NATIVE stage1 pre-reset RF ownership request=0x%x; release MAC access before reset\n", earlyOwner | 0x80000000);
    // Reference start_hw resets BZ before APM / firmware, then retakes ownership.
    uint16_t initialCommand = device->configRead16(kIOPCIConfigCommand);
    device->configWrite16(kIOPCIConfigCommand, initialCommand & ~4U);
    if (device->configRead16(kIOPCIConfigCommand) & 4) {
        XYLog("BE201-NATIVE stage1 initial PCI DMA disable failed; stop\n");
        map->release(); return false;
    }
    wr(gp, rd(gp) | (1U << 31)); // BZ software reset
    IOSleep(20);
    uint32_t resetGP = rd(gp);
    if (resetGP == 0xffffffff || (resetGP & ((1U << 31) | (1U << 7)))) {
        XYLog("BE201-NATIVE stage1 initial reset unverified gp=0x%x; stop\n", resetGP);
        map->release(); return false;
    }
    ready = setReady();
    XYLog("BE201-NATIVE stage1 startup reset gp=0x%x ownership_reclaimed=%u HWIF=0x%x\n",
          resetGP, ready, rd(0x000));
    if (!ready) {
        XYLog("BE201-NATIVE stage1 ownership reclaim failed; ROM-start skipped\n");
        map->release(); return false;
    }
    wr(0x088, 0x20); // write-only mailbox SET: signal only OS_ALIVE bit5
    XYLog("BE201-NATIVE stage1 OS_ALIVE signalled mailbox=0x%x\n", rd(0x088));
    // Reference Gen2 APM initialization, preserving unrelated CSR bits.
    wr(0x100, rd(0x100) | 0x00800000); // L1A_NO_L0S_RX
    wr(0x240, rd(0x240) | 0xffff0000); // FH wait threshold
    wr(0x000, rd(0x000) | 0x00080000); // HAP_WAKE_L1A
    wr(0x03c, rd(0x03c) | 2); // L0S_DISABLED
    // Linux iwl_finish_nic_init BZ: MAC_INIT + BZ_MAC_ACCESS_REQ, poll MAC_STATUS.
    wr(gp, original | init | request);
    unsigned int waited = 0;
    while (!(rd(gp) & status) && waited < 25000) {
        IODelay(10);
        waited += 10;
    }
    XYLog("BE201-NATIVE BZ wake status=%u waited_us=%u gp=0x%x\n",
          !!(rd(gp) & status), waited, rd(gp));
    bool usable=(rd(gp)&status) && (rd(0x28)&0xfff0)==0x460 && rd(0x9c)==0x20112200;
    if(!usable)wr(gp,rd(gp)&~request);
    map->release();return usable;
}
static BE201NativeEngineCallbacks::Outcome be201RunNativeImage(IOPCIDevice *device,
    const unsigned char *image, unsigned int size, BE201NativeEngineCallbacks &callbacks)
{
    bool booted=false;
    struct Workspace { BE201CommandMailbox::Command command;be201_airport::TxQueue::Frame frame; };
    struct WorkspaceOwner {
        Workspace *value;
        ~WorkspaceOwner(){if(value){be201_airport::wipe(value,sizeof(*value));IOFree(value,sizeof(*value));}}
    } owner{static_cast<Workspace*>(IOMalloc(sizeof(Workspace)))};
    if(!owner.value)return BE201NativeEngineCallbacks::SafeFailure;
    memset(owner.value,0,sizeof(Workspace));auto &workScratch=*owner.value;

    auto verified = static_cast<be201::Firmware *>(IOMalloc(sizeof(be201::Firmware)));
    if (!verified) return BE201NativeEngineCallbacks::SafeFailure;
    bool nativeValid = be201::parseFirmware({image, size}, *verified) && verified->major == 106 && verified->aliveVersion == 8;
    IOFree(verified, sizeof(be201::Firmware));
    unsigned tlcVersion=0;nativeValid=nativeValid&&be201::firmwareCommandVersion({image,size},15,5,tlcVersion)&&tlcVersion==6;
    unsigned mccNotificationVersion=0;be201::firmwareCommandVersion({image,size},0xc8,1,mccNotificationVersion,true);
    unsigned macPowerVersion=0;nativeValid=nativeValid&&be201::firmwareCommandVersion({image,size},0xa9,1,macPowerVersion)&&macPowerVersion==3;
    if (!nativeValid) { XYLog("BE201-NATIVE stage1 shared native firmware parser rejected image\n"); return BE201NativeEngineCallbacks::SafeFailure; }
    be201::Lifetime dmaLife;
    auto parent = device->getProperty("iommu-parent");
    IOMapper *mapper = OSDynamicCast(IOMapper, parent);
    if (parent && !mapper) {
        XYLog("BE201-NATIVE stage1 unresolved device mapper; stop\n"); return BE201NativeEngineCallbacks::SafeFailure;
    }
    if (!mapper) mapper = IOMapper::gSystem;
    if (reinterpret_cast<uintptr_t>(mapper) & 3) {
        XYLog("BE201-NATIVE stage1 unresolved system mapper; stop\n"); return BE201NativeEngineCallbacks::SafeFailure;
    }
    if (mapper) mapper->retain();
    const unsigned int maxMappings = 3 * be201_native_engine::MaxDramEntries + 1 + 11 + be201_native_engine::RxRingCount;
    auto mappings = static_cast<be201ImageMapping *>(IOMalloc(sizeof(be201ImageMapping) * maxMappings));
    if (!mappings) { if (mapper) mapper->release(); return BE201NativeEngineCallbacks::SafeFailure; }
    memset(mappings, 0, sizeof(be201ImageMapping) * maxMappings);
    struct iwl_context_info_dram_nonfseq dram = {};
    unsigned int counts[3] = {}, group = 0, used = 0, pos = 88;
    uint64_t payloadBytes = 0;
    unsigned int imlCount = 0, imlIndex = 0;
    uint32_t umacError = 0, lmacError = 0;
    bool valid = true;
    auto u32 = [image](unsigned int off) -> uint32_t {
        uint32_t v; memcpy(&v, image + off, 4); return OSSwapLittleToHostInt32(v);
    };
    XYLog("BE201-NATIVE stage1 firmware DMA layout begin; no ROM-start\n");
    while (pos < size && valid) {
        if (size - pos < 8) { valid = false; break; }
        uint32_t type = u32(pos), length = u32(pos + 4); pos += 8;
        uint32_t padded = (length + 3) & ~3U;
        if (length > size - pos || padded < length || padded > size - pos) { valid = false; break; }
        // Firmware supplies authoritative SRAM addresses, available before ALIVE.
        if (type == 54) {
            if (length != sizeof(struct iwl_umac_debug_addrs)) { valid = false; break; }
            umacError = u32(pos) & ~0xc0000000U;
        }
        if (type == 55) {
            if (length != sizeof(struct iwl_lmac_debug_addrs)) { valid = false; break; }
            lmacError = u32(pos) & ~0xc0000000U;
        }
        if (type != 19 && type != 52) { pos += padded; continue; }
        const unsigned char *data = image + pos;
        unsigned int bytes = length;
        if (type == 19) {
            if (length < 4) { valid = false; break; }
            uint32_t sectionOffset = u32(pos);
            if (sectionOffset == 0xffffccccU || sectionOffset == 0xaaaabbbbU) {
                unsigned int expected = group == 0 ? 0xffffccccU : 0xaaaabbbbU;
                if (group >= 2 || sectionOffset != expected || length != 8 || u32(pos + 4) != 0) { valid = false; break; }
                ++group; pos += padded; continue;
            }
            if (counts[group] >= be201_native_engine::MaxDramEntries) { valid = false; break; }
            data += 4; bytes -= 4;
        } else {
            if (++imlCount != 1 || bytes != 13944) { valid = false; break; }
        }
        if (!bytes || bytes > 32768 || used >= maxMappings) { valid = false; break; }
        if (type == 52) imlIndex = used;
        auto &m = mappings[used++]; dmaLife.allocate();
        m.length = (bytes + 4095U) & ~4095U;
        m.memory = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
                kIODirectionInOut | kIOMemoryPhysicallyContiguous, m.length, (1ULL << 36) - 1);
        if (!m.memory) { valid = false; break; }
        if (m.memory->prepare() != kIOReturnSuccess) { valid = false; break; }
        m.prepared = true;
        memset(m.memory->getBytesNoCopy(), 0, m.length);
        memcpy(m.memory->getBytesNoCopy(), data, bytes);
        m.command = IODMACommand::withSpecification(kIODMACommandOutputHost64, 36,
                m.length, IODMACommand::kMapped, m.length, 4096, mapper);
        if (!m.command || m.command->setMemoryDescriptor(m.memory) != kIOReturnSuccess) { valid = false; break; }
        IODMACommand::Segment64 segment = {}; UInt64 offset = 0; UInt32 count = 1;
        IOReturn rc = m.command->gen64IOVMSegments(&offset, &segment, &count);
        m.address = segment.fIOVMAddr;
        valid = rc == kIOReturnSuccess && count == 1 && offset == m.length &&
                segment.fLength >= m.length && m.address < (1ULL << 36) &&
                m.length <= (1ULL << 36) - m.address && !(m.address & 4095);
        for (unsigned int n = 0; n + 1 < used && valid; ++n)
            valid = m.address + m.length <= mappings[n].address ||
                    mappings[n].address + mappings[n].length <= m.address;
        if (!valid) { XYLog("BE201-NATIVE stage1 DMA failure index=%u rc=0x%x\n", used - 1, rc); break; }
        valid = memcmp(m.memory->getBytesNoCopy(), data, bytes) == 0;
        if (type == 19) {
            uint64_t address = OSSwapHostToLittleInt64(m.address);
            if (group == 0) dram.lmac_img[counts[group]] = address;
            else if (group == 1) dram.umac_img[counts[group]] = address;
            else dram.virtual_img[counts[group]] = address;
            ++counts[group];
        }
        payloadBytes += bytes;
        pos += padded;
    }
    valid = valid && pos == size && group == 2 && counts[0] == 29 &&
            counts[1] == 20 && counts[2] == 20 && imlCount == 1 && used == 70;
    // Read back populated context addresses before releasing any mappings.
    for (unsigned int g = 0; g < 3 && valid; ++g) {
        const uint64_t *entries = g == 0 ? dram.lmac_img : g == 1 ? dram.umac_img : dram.virtual_img;
        for (unsigned int n = 0; n < counts[g]; ++n) {
            uint64_t address; memcpy(&address, entries + n, 8);
            address = OSSwapLittleToHostInt64(address);
            bool found = false;
            for (unsigned int j = 0; j < used; ++j) found = found || mappings[j].address == address;
            valid = valid && found;
        }
    }
    XYLog("BE201-NATIVE stage1 firmware DMA layout valid=%u LMAC=%u UMAC=%u paging=%u IML=%u mappings=%u payload=%llu\n",
          valid, counts[0], counts[1], counts[2], imlCount, used, payloadBytes);
    // Create the Gen3 boot context and fully backed command/completion rings.
    // All allocations remain owned until BZ bus-master-disable acknowledges.
    auto allocate = [&](uint64_t bytes) -> int {
        if (!valid || used >= maxMappings) return -1;
        unsigned int index = used++; dmaLife.allocate();
        auto &m = mappings[index];
        m.length = (bytes + 4095) & ~4095ULL;
        m.memory = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
                kIODirectionInOut | kIOMemoryPhysicallyContiguous, m.length, (1ULL << 36) - 1);
        if (!m.memory || m.memory->prepare() != kIOReturnSuccess) { valid = false; return -1; }
        m.prepared = true;
        memset(m.memory->getBytesNoCopy(), 0, m.length);
        m.command = IODMACommand::withSpecification(kIODMACommandOutputHost64, 36,
                m.length, IODMACommand::kMapped, m.length, 4096, mapper);
        if (!m.command || m.command->setMemoryDescriptor(m.memory) != kIOReturnSuccess) { valid = false; return -1; }
        IODMACommand::Segment64 seg = {}; UInt64 offset = 0; UInt32 count = 1;
        IOReturn rc = m.command->gen64IOVMSegments(&offset, &seg, &count);
        m.address = seg.fIOVMAddr;
        valid = rc == kIOReturnSuccess && count == 1 && offset == m.length &&
                seg.fLength >= m.length && m.address < (1ULL << 36) &&
                m.length <= (1ULL << 36) - m.address && !(m.address & 4095);
        for (unsigned int n = 0; n < index && valid; ++n)
            valid = m.address + m.length <= mappings[n].address ||
                    mappings[n].address + mappings[n].length <= m.address;
        return valid ? static_cast<int>(index) : -1;
    };
    int scratch = allocate(sizeof(struct iwl_prph_scratch));
    int info = allocate(4096);
    int context = allocate(sizeof(struct iwl_context_info_v2));
    int rxFree = allocate(be201_native_engine::RxRingCount * 16);
    int rxStatus = allocate(4096);
    int rxComplete = allocate(be201_native_engine::RxRingCount * 4); // native BZ completion: le16 RBID/u8 flags/u8 reserved
    int tx = allocate(be201_native_engine::CommandRingCount * 256);
    // Exact embedded PNVM, selected by native ALIVE SKU 00061121/0/0 and BZ/FM hardware.
    unsigned int pnvmOffsets[2] = {}, pnvmLengths[2] = {}, pnvmChunks = 0;
    uint32_t pnvmVersion = 0; bool pnvmHardware = false, fragmentedPnvm = false, pnvmPrepared = false;
    auto fwLayout = static_cast<be201::Firmware *>(IOMalloc(sizeof(be201::Firmware)));
    auto pnvmLayout = static_cast<be201::Pnvm *>(IOMalloc(sizeof(be201::Pnvm)));
    const uint32_t knownSku[3] = {0x61121, 0, 0};
    if (fwLayout && pnvmLayout && be201::parseFirmware({image, size}, *fwLayout) &&
        be201::selectPnvm(fwLayout->pnvm, knownSku, 0x46, 0x112, *pnvmLayout)) {
        fragmentedPnvm = fwLayout->fragmented; pnvmHardware = pnvmLayout->hardware;
        pnvmVersion = pnvmLayout->version; pnvmChunks = pnvmLayout->count;
        pnvmPrepared = fragmentedPnvm && pnvmChunks == 2 && pnvmVersion == 0x08ec954f &&
                       pnvmLayout->chunks[0].size == 1656 && pnvmLayout->chunks[1].size == 27820;
        if (pnvmPrepared) for (unsigned int n = 0; n < 2; ++n) {
            pnvmOffsets[n] = unsigned(pnvmLayout->chunks[n].data - image);
            pnvmLengths[n] = unsigned(pnvmLayout->chunks[n].size);
        }
    }
    if (fwLayout) IOFree(fwLayout, sizeof(be201::Firmware));
    if (pnvmLayout) IOFree(pnvmLayout, sizeof(be201::Pnvm));
    int pnvmDescriptors = -1;
    unsigned int pnvmBytes = 0;
    if (pnvmPrepared) {
        pnvmDescriptors = allocate(64 * sizeof(uint64_t));
        if (pnvmDescriptors < 0) pnvmPrepared = false;
        for (unsigned int n = 0; n < 2 && pnvmPrepared; ++n) {
            int chunk = allocate(pnvmLengths[n]);
            if (chunk < 0) { pnvmPrepared = false; break; }
            memcpy(mappings[chunk].memory->getBytesNoCopy(), image + pnvmOffsets[n], pnvmLengths[n]);
            auto addresses = static_cast<uint64_t *>(mappings[pnvmDescriptors].memory->getBytesNoCopy());
            addresses[n] = OSSwapHostToLittleInt64(mappings[chunk].address);
            pnvmBytes += pnvmLengths[n];
        }
    }
    XYLog("BE201-NATIVE stage1 embedded PNVM prepared=%u SKU=00061121/0/0 hw_match=%u fragmented=%u version=0x%x chunks=%u bytes=%u\n",
          pnvmPrepared, pnvmHardware, fragmentedPnvm, pnvmVersion, pnvmChunks, pnvmBytes);
    // Linux initializes every unused TFD with a mapped INVALID_WR_PTR_CMD, not zeros.
    // One coherent page holds dummy header at0 and aligned command first-TB at64.
    int initCommand = allocate(4096);
    int nvmCapture = allocate(4096);
    int smemCapture = allocate(4096);
    int mccCapture = allocate(4096);
    int scanCommand = allocate(4096);
    int scanPackets=allocate(4096);
    int scanNetworks=allocate(4096);
    int postScanCommands=allocate(8192);
    int auxTx=allocate(128*256),auxByteCounts=allocate(4096);
    int peerTx=allocate(128*256),peerByteCounts=allocate(4096);
    int authData=allocate(4096);
    int wpaArena=allocate(128*4096);
    int dataTx=allocate(128*256),dataByteCounts=allocate(4096);
    if (valid && initCommand >= 0) {
        auto commandPage = static_cast<unsigned char *>(mappings[initCommand].memory->getBytesNoCopy());
        commandPage[0] = 6; commandPage[1] = 0x0f;
        commandPage[2] = 0xff; commandPage[3] = 0xff; // native invalid sequenceffff, length0/version0
        uint16_t count = OSSwapHostToLittleInt16(1), length = OSSwapHostToLittleInt16(8);
        uint64_t address = OSSwapHostToLittleInt64(mappings[initCommand].address);
        for (unsigned int n = 0; n < be201_native_engine::CommandRingCount; ++n) {
            auto descriptor = static_cast<unsigned char *>(mappings[tx].memory->getBytesNoCopy()) + n * 256;
            memcpy(descriptor, &count, 2); memcpy(descriptor + 2, &length, 2); memcpy(descriptor + 4, &address, 8);
        }
        XYLog("BE201-NATIVE stage1 native TX init slots=%u invalid_cmd=0f:06 seq=ffff TBlen=8 firstTBoffset=64\n", be201_native_engine::CommandRingCount);
    }
    if(valid && auxTx>=0){auto descriptors=static_cast<iwl_tfh_tfd*>(mappings[auxTx].memory->getBytesNoCopy());
        for(unsigned i=0;i<128;++i)if(!be201::commandTfd(descriptors[i],mappings[initCommand].address,8)){valid=false;break;}}
    if(valid && peerTx>=0){auto descriptors=static_cast<iwl_tfh_tfd*>(mappings[peerTx].memory->getBytesNoCopy());
        for(unsigned i=0;i<128;++i)if(!be201::commandTfd(descriptors[i],mappings[initCommand].address,8)){valid=false;break;}}
    if(valid&&dataTx>=0){auto descriptors=static_cast<iwl_tfh_tfd*>(mappings[dataTx].memory->getBytesNoCopy());for(unsigned i=0;i<128;++i)if(!be201::commandTfd(descriptors[i],mappings[initCommand].address,8)){valid=false;break;}}
    unsigned int rxBufferStart = used;
    if (valid) {
        for (unsigned int n = 0; n < be201_native_engine::RxRingCount && valid; ++n) {
            int buffer = allocate(4096);
            if (buffer < 0) break;
            auto descriptor = static_cast<unsigned char *>(mappings[rxFree].memory->getBytesNoCopy()) + n * 16;
            uint16_t rbid = OSSwapHostToLittleInt16(n + 1); // native virtual IDs are one-based, zero invalid
            uint64_t address = OSSwapHostToLittleInt64(mappings[buffer].address);
            memcpy(descriptor, &rbid, 2);
            memcpy(descriptor + 8, &address, 8);
        }
    }
    XYLog("BE201-NATIVE stage1 boot buffers ready=%u mappings=%u RXslots=%u\n", valid, used, be201_native_engine::RxRingCount);
    if (valid) {
        auto sc = static_cast<struct iwl_prph_scratch *>(mappings[scratch].memory->getBytesNoCopy());
        sc->ctrl_cfg.version.mac_id = OSSwapHostToLittleInt16(0x461);
        sc->ctrl_cfg.version.size = OSSwapHostToLittleInt16(sizeof(*sc) / 4);
        sc->ctrl_cfg.control.control_flags = OSSwapHostToLittleInt32(
                (1U<<16) | (1U<<17) |
                ((3U<<18) & (3U<<18)));
        sc->ctrl_cfg.rbd_cfg.free_rbd_addr = OSSwapHostToLittleInt64(mappings[rxFree].address);
        // Native UefiCnvCommonSTEP payload from this exact9350:01 00 00 00 00 00.
        // Current Linux packs revision/channel/radio into mailboxes at offsets76/80.
        // New fields consume old reserved space; the DRAM map stays at offset124.
        static_assert(offsetof(iwl_prph_scratch_ctrl_cfg, step_cfg) == 76, "native STEP ABI");
        sc->ctrl_cfg.step_cfg.mbx_addr_0 = OSSwapHostToLittleInt32(1);
        sc->ctrl_cfg.step_cfg.mbx_addr_1 = 0;
        XYLog("BE201-NATIVE stage1 native BIOS context STEP_mbx0=0x%x STEP_mbx1=0x%x ext_clock=0 ext_control=0\n",
              OSSwapLittleToHostInt32(sc->ctrl_cfg.step_cfg.mbx_addr_0), OSSwapLittleToHostInt32(sc->ctrl_cfg.step_cfg.mbx_addr_1));
        memcpy(&sc->dram.common, &dram, sizeof(dram));
        auto ctx = static_cast<struct iwl_context_info_v2 *>(mappings[context].memory->getBytesNoCopy());
        ctx->prph_info_base_addr = OSSwapHostToLittleInt64(mappings[info].address);
        ctx->prph_scratch_base_addr = OSSwapHostToLittleInt64(mappings[scratch].address);
        ctx->prph_scratch_size = OSSwapHostToLittleInt32(be201::scratchDmaSpan);
        ctx->cr_head_idx_arr_base_addr = OSSwapHostToLittleInt64(mappings[rxStatus].address);
        ctx->tr_tail_idx_arr_base_addr = OSSwapHostToLittleInt64(mappings[info].address + 2048);
        ctx->cr_tail_idx_arr_base_addr = OSSwapHostToLittleInt64(mappings[info].address + 3072);
        ctx->mtr_base_addr = OSSwapHostToLittleInt64(mappings[tx].address);
        ctx->mcr_base_addr = OSSwapHostToLittleInt64(mappings[rxComplete].address);
        ctx->mtr_size = OSSwapHostToLittleInt16(be201_native_engine::commandExponent(be201_native_engine::CommandRingCount));
        ctx->mcr_size = OSSwapHostToLittleInt16(be201_native_engine::ringExponent(be201_native_engine::RxRingCount));
        auto map = device->mapDeviceMemoryWithIndex(0);
        if (map && map->getLength() >= 0x28c0) {
            auto regs = reinterpret_cast<volatile uint32_t *>(map->getVirtualAddress());
            auto read = [regs](unsigned int off) -> uint32_t {
                return OSSwapLittleToHostInt32(regs[off / 4]);
            };
            auto write = [regs](unsigned int off, uint32_t v) {
                regs[off / 4] = OSSwapHostToLittleInt32(v); OSSynchronizeIO();
            };
            auto write64 = [&](unsigned int off, uint64_t v) {
                write(off, static_cast<uint32_t>(v)); write(off + 4, static_cast<uint32_t>(v >> 32));
            };
            uint8_t msi = 0, msix = 0, cap = device->configRead8(0x34) & 0xfc;
            bool seen[256] = {};
            for (unsigned int n = 0; cap >= 0x40 && n < 48; ++n) {
                if (seen[cap]) break; seen[cap] = true;
                if (device->configRead8(cap) == 5) msi = cap;
                if (device->configRead8(cap) == 0x11) msix = cap;
                cap = device->configRead8(cap + 1) & 0xfc;
            }
            uint16_t mc = msi ? device->configRead16(msi + 2) : 0;
            uint16_t xc = msix ? device->configRead16(msix + 2) : 0;
            uint16_t pc = device->configRead16(kIOPCIConfigCommand);
            uint32_t gp = read(0x24);
            // IOPCIFamily may leave MSI-X enabled after native interrupt enumeration.
            // Only take over while PCI bus mastering is off and startup reset has
            // completed. Preserve the original control for every safe exit.
            uint16_t originalMsix = xc;
            bool modeTaken = false;
            bool resetIdle = gp != 0xffffffff && (gp & (1U << 20)) &&
                !(gp & ((1U << 7) | (1U << 29) | (1U << 31)));
            if (msi && msix && !(mc & 1) && !(pc & 4) && resetIdle && (xc & 0x8000)) {
                device->configWrite16(msix + 2, xc | 0x4000U);
                bool globallyMasked = (device->configRead16(msix + 2) & 0x4000U) != 0;
                if (globallyMasked) device->configWrite16(msix + 2, (xc | 0x4000U) & ~0x8000U);
                xc = device->configRead16(msix + 2);
                modeTaken = globallyMasked && (xc & 0xc000U) == 0x4000U;
                XYLog("BE201-NATIVE stage2 preexisting MSI-X takeover original=0x%x current=0x%x PCI_master_off=%u verified=%u\n", originalMsix, xc, !(pc & 4), modeTaken);
            }
            bool canStart = (read(0x000) & 0x00400000) &&
                            msi && msix && !(mc & 1) && !(xc & 0x8000) &&
                            gp != 0xffffffff && (gp & (1U << 20)) &&
                            !(gp & ((1U << 7) | (1U << 29) | (1U << 31)));
            if (canStart) {
                
                // MSI-X mode, Function Mask set. No table/vector changes or IRQ delivery.
                uint32_t vectorControl = read(0x200c);
                device->configWrite16(msix + 2, xc | 0xc000);
                write(0x200c, vectorControl | 1); // keep vector0 masked as well
                write(0x00c, 0); write(0x2804, 0xffffffff); write(0x280c, 0xffffffff);
                write(0x008, 0xffffffff); write(0x2800, 0xffffffff); write(0x2808, 0xffffffff);
                write(0x05c, 2 | 4); // clear SW RF-kill / command blocked handshake
                device->configWrite16(kIOPCIConfigCommand, pc | 4 | 0x400); // inhibit legacy INTx
                bool enabled = !!(device->configRead16(kIOPCIConfigCommand) & 4);
                bool masked = (device->configRead16(msix + 2) & 0xc000) == 0xc000;
                if (enabled && masked) {
                    // Reference iwl_pcie_conf_msix_hw: configure NIC mode, not only PCI capability.
                    write(0x444, 0xd05c00 | (3U << 24));
                    write(0x44c, 1U << 25); // UREG_CHICK_MSIX_ENABLE
                    write(0x448, 0xd05c00 | (3U << 24));
                    uint32_t nicInterruptMode = read(0x450);
                    auto ivar = reinterpret_cast<volatile uint8_t *>(map->getVirtualAddress());
                    ivar[0x2880] = 0x80; // RXqueue0 -> vector0, non-auto-clear
                    ivar[0x2881] = 0x80;
                    const unsigned int causeIndexes[] = {0x10, 0x11, 0x12, 0x15, 0x17, 0x2d};
                    for (unsigned int i = 0; i < sizeof(causeIndexes) / sizeof(causeIndexes[0]); ++i)
                        ivar[0x2890 + causeIndexes[i]] = 0x80;
                    OSSynchronizeIO();
                    const uint32_t hwCauses = (1U << 0) | (1U << 1) | (1U << 2) |
                                              (1U << 5) | (1U << 7) | (1U << 29);
                    write(0x2804, ~3U); // RX0/1 causes enabled inside device
                    write(0x280c, ~hwCauses);
                    XYLog("BE201-NATIVE stage1 NIC interrupt setup UREG_CHICK=0x%x HWmask=0x%x FHmask=0x%x global_mask=%u vector0_mask=%u INTx_disabled=%u\n",
                          nicInterruptMode, read(0x280c), read(0x2804),
                          !!(device->configRead16(msix + 2) & 0x4000), !!(read(0x200c) & 1),
                          !!(device->configRead16(kIOPCIConfigCommand) & 0x400));
                    write(0x0a8, read(0x0a8) | 0x800fffff); // shadow registers
                    auto coalescing = reinterpret_cast<volatile uint8_t *>(map->getVirtualAddress());
                    coalescing[0x004] = 0x40; OSSynchronizeIO(); // byte-sized register
                    XYLog("BE201-NATIVE stage1 NIC init GIO=0x%x chicken=0x%x HPET=0x%x HWIF=0x%x shadow=0x%x\n",
                          read(0x03c), read(0x100), read(0x240), read(0x000), read(0x0a8));
                    write64(0x118, mappings[context].address);
                    write64(0x120, mappings[imlIndex].address);
                    write(0x128, 13944);
                    write(0x000, read(0x000) | 2);
                    write(0x02c, 0x01010101);
                    OSSynchronizeIO();
                    auto irq = new BE201NativeIRQ;
                    bool irqReady = irq && irq->setup(device);
                    XYLog("BE201-NATIVE stage1 native IRQ route ready=%u scratch_header_dwords=%u DMAspan=%u\n", irqReady,
                          OSSwapLittleToHostInt16(sc->ctrl_cfg.version.size), unsigned(be201::scratchDmaSpan));
                    if (irqReady && irq->arm()) {
                    XYLog("BE201-NATIVE stage1 issuing BZ ROM-start; native MSI-X interrupts enabled\n");
                    dmaLife.start();
                    write(0x024, read(0x024) | (1U << 7));
                    // Native successful Linux trace retains MAC_ACCESS_REQ through ROM startup/ALIVE.
                    auto mirror = static_cast<volatile uint32_t *>(mappings[info].memory->getBytesNoCopy());
                    auto head = static_cast<volatile uint16_t *>(mappings[rxStatus].memory->getBytesNoCopy());
                    uint64_t start, now, elapsed; start=now=elapsed=0;
                    clock_get_uptime(&start);
                    bool posted = false, received = false;
                    UInt64 rxPostElapsed = 0;
                    struct BootSample {
                        unsigned int n, head;
                        UInt64 elapsed;
                        uint32_t gp, scratch, iml, legacy, hw, fh, boot, ipc;
                    };
                    static_assert(sizeof(BootSample)*12<=1024,"bounded boot sample workspace");
                    auto samples=reinterpret_cast<BootSample*>(static_cast<uint8_t*>(mappings[authData].memory->getBytesNoCopy())+1024);memset(samples,0,sizeof(BootSample)*12);
                    unsigned int sampleCount = 0, firstId = 0, firstCmd = 0, firstGroup = 0, firstPayload = 0;
                    uint16_t aliveStatus = 0;
                    bool alivePacket = false;
                    struct RxSample { unsigned int slot, id, cmd, group, length; uint32_t words[4]; };
                    auto rxSamples=reinterpret_cast<RxSample*>(static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+2048);
                    static_assert(sizeof(RxSample)*32<=1216,"bounded RX metadata fits command page");
                    unsigned int consumed = 0, rxSampleCount = 0;
                    uint32_t aliveWords[38] = {};
                    unsigned int aliveLength = 0;
                    bool rxInvalid = false;
                    bool pnvmKicked = false, pnvmComplete = false, pnvmSkuValid = false;
                    bool pnvmAccessTimeout = false;
                    uint32_t pnvmStatus = 0xffffffff;
                    bool initSubmitted = false, initResponse = false;
                    bool phySubmitted=false,phyResponse=false,initComplete=false;
                    unsigned configSubmitted=0,configReplied=0,smemLength=0,mccLength=0;uint32_t configStatus[12]={};
                    be201::BootMac bootMac;
                    bool auxQueueValid=false;uint16_t auxQid=0,auxFlags=0,auxPointer=0;
                    uint16_t peerQid=0,dataQid=0;
                    bool commandPending=false;unsigned commandPointer=15,commandSequence=0;
                    uint64_t commandAt=0,managementPendingAt=0;bool managementControlPending=false;
                    bool nvmSubmitted=false,nvmResponse=false;unsigned nvmLength=0;uint32_t nvmFlags=0;
                    uint32_t initResponseFlags = 0;
                    unsigned int initResponsePayload = 0;
                    // All RX buffers carry native one-based IDs; zero is forbidden.

                    be201::RxProgress rxProgress;be201::TxWindow networkProgress;
                    be201::TxProgress managementProgress;unsigned txReplyRejected=0,txReplySamples=0,baSamples=0,baReclaimed=0;uint64_t networkPendingAt=0;
                    unsigned int lastHead = 0;
                    uint32_t lastCause = 0;
                    // Service firmware ALIVE promptly; successful Linux trace posts RX within ~0.2ms.
                    BE201RxService rxService;bool rxBacklogged=false;
                    for (unsigned int n = 0; booted || n<15000U; ++n) {
                        if(rxService.shouldYield(booted,rxBacklogged))IOSleep(1);
                        clock_get_uptime(&now);
                        absolutetime_to_nanoseconds(now - start, &elapsed);
                        uint32_t cause = read(0x2808) | irq->causes();
                        unsigned int rxHead = OSSwapLittleToHostInt16(*head) & (be201_native_engine::RxRingCount - 1);
                        uint64_t interruptPostTime = 0;
                        if (!posted && irq->posted(interruptPostTime)) {
                            posted = true;
                            if (interruptPostTime >= start) absolutetime_to_nanoseconds(interruptPostTime - start, &rxPostElapsed);
                        }
                        if (n == 0 || cause != lastCause || rxHead != lastHead || elapsed >= 1000000000ULL) {
                            if (!booted && sampleCount < 12) {
                                auto &sample = samples[sampleCount++];
                                sample.n = n; sample.elapsed = elapsed; sample.head = rxHead;
                                sample.gp = read(0x24); sample.scratch = read(0x2c); sample.iml = read(0x12c);
                                sample.legacy = read(0x008); sample.hw = cause; sample.fh = read(0x2800);
                                sample.boot = OSSwapLittleToHostInt32(mirror[0]);
                                sample.ipc = OSSwapLittleToHostInt32(mirror[1]);
                            }
                        }
                        lastCause = cause; lastHead = rxHead;
                        // Stock native ring count minus eight backed buffers; inspect at most16 completions with bounded metadata.
                        OSSynchronizeIO();
                        if (rxHead >= be201_native_engine::RxRingCount) rxInvalid = true;
                        unsigned drainedThisPass=0;bool receivePending=false;
                        while (!rxInvalid && rxProgress.available(rxHead) && (booted || consumed<32768) && drainedThisPass++<256) {
                            auto completion = static_cast<unsigned char *>(mappings[rxComplete].memory->getBytesNoCopy());
                            iwl_rx_completion_desc_bz descriptor;
                            memcpy(&descriptor, completion + rxProgress.read * sizeof(descriptor), sizeof(descriptor));
                            unsigned int bufferIndex = 0;
                            if (!be201::completion(descriptor, be201_native_engine::RxRingCount, bufferIndex) || rxBufferStart + bufferIndex >= used) {
                                rxInvalid = true; break;
                            }
                            unsigned int id = bufferIndex + 1;
                            auto packet = static_cast<unsigned char *>(mappings[rxBufferStart + id - 1].memory->getBytesNoCopy());
                            uint32_t rawLength; memcpy(&rawLength, packet, 4);
                            unsigned int length = OSSwapLittleToHostInt32(rawLength) & 0x3fff;
                            if (length < 4 || length > 4092) { rxInvalid = true; break; }
                            auto &sample = rxSamples[rxSampleCount<32?rxSampleCount++:31];
                            sample.slot = consumed; sample.id = id; sample.cmd = packet[4]; sample.group = packet[5]; sample.length = length - 4;
                            unsigned int copied = sample.length < sizeof(sample.words) ? sample.length : sizeof(sample.words);
                            memcpy(sample.words, packet + 8, copied);
                            if (!received) { firstId = id; firstCmd = packet[4]; firstGroup = packet[5]; firstPayload = length - 4; }
                            if (packet[4] == 1 && packet[5] == 0 && length - 4 >= 2) {
                                iwl_alive_ntf notification;
                                if (!be201::alive({packet + 8, length - 4}, notification)) { rxInvalid = true; break; }
                                aliveStatus = be201::le16(&notification.status); alivePacket = true; aliveLength = length - 4;
                                unsigned int aliveCopy = aliveLength < sizeof(aliveWords) ? aliveLength : sizeof(aliveWords);
                                memcpy(aliveWords, packet + 8, aliveCopy);
                            }
                            if (packet[4] == 0xfe && packet[5] == 0x0c && length - 4 == 4) {
                                uint32_t status; memcpy(&status, packet + 8, 4);
                                pnvmStatus = OSSwapLittleToHostInt32(status); pnvmComplete = true;
                            }
                            uint16_t sequence; memcpy(&sequence, packet + 6, 2);
                            if (initSubmitted && packet[4] == 3 && packet[5] == 2 && !OSSwapLittleToHostInt16(sequence)) {
                                initResponse = true; initResponseFlags = OSSwapLittleToHostInt32(rawLength);
                                initResponsePayload = length - 4;
                            }
                            if(phySubmitted && packet[4]==0x6a && (packet[5]==0 || packet[5]==1) && OSSwapLittleToHostInt16(sequence)==1) phyResponse=true;
                            if(packet[4]==4 && packet[5]==0) initComplete=true;
                            if(nvmSubmitted && packet[4]==2 && packet[5]==0x0c && OSSwapLittleToHostInt16(sequence)==2){
                                nvmLength=length-4;nvmFlags=OSSwapLittleToHostInt32(rawLength);
                                memcpy(mappings[nvmCapture].memory->getBytesNoCopy(),packet+8,nvmLength);nvmResponse=true;
                            }
                            unsigned seq=OSSwapLittleToHostInt16(sequence);
                            if(configSubmitted>configReplied && seq==3+configReplied){
                                const unsigned opcodes[12]={0,0x98,0x9b,0xc8,1,4,0x77,0x0c,8,9,0x0b,0x17},groups[12]={2,1,1,1,2,4,1,1,3,3,3,5};
                                if(packet[4]==opcodes[configReplied] && packet[5]==groups[configReplied]){
                                    if(!configReplied){smemLength=length-4;memcpy(mappings[smemCapture].memory->getBytesNoCopy(),packet+8,smemLength);}
                                    if(configReplied==3){if(length-4>4096){rxInvalid=true;break;}mccLength=length-4;memcpy(mappings[mccCapture].memory->getBytesNoCopy(),packet+8,mccLength);}
                                    if(configReplied==11)auxQueueValid=be201::queueResponse({packet+8,length-4},auxQid,auxFlags,auxPointer);
                                    if(length-4>=4)configStatus[configReplied]=be201::le32(packet+8);
                                    XYLog("BE201-NATIVE stage15 config ACK step=%u opcode=%02x group=%02x seq=%u payload=%u\n",configReplied,packet[4],packet[5],seq,length-4);
                                    ++configReplied;
                                }
                            }

                            // Firmware changed its regulatory source: discard cached active-scan permission.
                            if(packet[4]==0xc9 && (packet[5]==0 || packet[5]==1)){
                                if(booted)callbacks.regulatory(packet+8,length-4,0);else mccLength=0;
                            }
                            if (booted && commandPending && seq == commandSequence &&
                                packet[4] == workScratch.command.opcode &&
                                (packet[5] ? packet[5] : 1) == workScratch.command.group) {
                                if (workScratch.command.opcode == 23 && workScratch.command.group == 5 &&
                                    workScratch.command.bytes == sizeof(be201_mac::iwl_scd_queue_cfg_cmd) &&
                                    be201::le32(workScratch.command.payload) == 0) {
                                    uint16_t qid=0, flags=0, pointer=0;
                                    if (!be201::queueResponse({packet+8,length-4},qid,flags,pointer) ||
                                        pointer || qid > 255 || qid == auxQid) { rxInvalid=true; break; }
                                    if (workScratch.command.payload[8] == 15) peerQid=qid;
                                    else if (workScratch.command.payload[8] == 0) dataQid=qid;
                                }
                                if(!callbacks.commandReply(workScratch.command.ticket.epoch, commandSequence,
                                    workScratch.command.opcode, workScratch.command.group, 0, packet+8, length-4)){rxInvalid=true;break;}
                                be201_airport::wipe(mappings[postScanCommands].memory->getBytesNoCopy(),
                                    BE201CommandMailbox::MaxCommandBytes+8);
                                be201_airport::wipe(&workScratch.command,sizeof(workScratch.command));
                                commandPending=false;
                            }
                            if(booted && (packet[4]==0xc2 || packet[4]==0xc3) && (packet[5]==0 || packet[5]==1)){
                                callbacks.receiveRelease(packet[4],packet+8,length-4);
                                // A release notification can deliver buffered MPDUs without
                                // a new RX_MPDU. Flush its partial batch at this pass's end.
                                receivePending=true;
                            }
                            if (booted && packet[4]==0xc1 && packet[5]==0) {
                                callbacks.receive(packet+8,length-4);receivePending=true;
                            }
                            if (booted && packet[4]==0x0f && (packet[5]==0 || packet[5]==1))
                                callbacks.scanCompleteStatus(packet+8,length-4);
                            if(booted && packet[4]==0xc5 && (packet[5]==0 || packet[5]==1)){
                                BE201BAResponse reply{};bool valid=BE201BAResponse::parse(packet+8,length-4,reply);
                                unsigned count=valid?reply.reclaim(dataQid,networkProgress):0;
                                baReclaimed+=count;
                                if(baSamples++<8)XYLog("BE201-TX-BA valid=%u bytes=%u station=%u entries=%u reclaimed=%u total=%u next=%u completed=%u pending=%u\n",valid,length-4,reply.station,reply.count,count,baReclaimed,networkProgress.next,networkProgress.completed,networkProgress.pending);
                                // Linux marks reclaimed frames ACKed; terminal failures arrive individually.
                                if(count){callbacks.transmitted(false,count,1,reply.retries,reply.rate);networkPendingAt=elapsed;}
                            }
                            if(booted && packet[4]==0x1c && length>=12 && txReplyRejected<16 &&
                               (length<52 || packet[8]!=1)){
                                ++txReplyRejected;XYLog("BE201-TX-AUDIT unsupported response bytes=%u count=%u group=%u\n",length-4,packet[8],packet[5]);
                            }
                            if (booted && packet[4]==0x1c && (packet[5]==0 || packet[5]==1)) {
                                be201::AuthTxResponse reply;
                                if (dataQid && be201::authenticationTxResponse({packet+8,length-4},dataQid,reply)) {
                                    unsigned before=networkProgress.completed,pending=networkProgress.pending;
                                    unsigned count=networkProgress.finish(reply.ssn);
                                    if(!count)++txReplyRejected;
                                    if(txReplySamples<8 || (!count && txReplyRejected<=16)){
                                        ++txReplySamples;XYLog("BE201-TX-AUDIT q=%u ssn=%u completed=%u next=%u pending=%u reclaimed=%u status=0x%x rejected_total=%u\n",dataQid,reply.ssn,before,networkProgress.next,pending,count,reply.status,txReplyRejected);
                                    }
                                    if(count){ callbacks.transmitted(false,count,reply.status,reply.retries,reply.rate); networkPendingAt=elapsed; }
                                }
                                if (peerQid && be201::authenticationTxResponse({packet+8,length-4},peerQid,reply) &&
                                    managementProgress.finish(reply.ssn)) {
                                    if(managementControlPending)callbacks.controlTransmitted(reply.status);
                                    managementControlPending=false;
                                    callbacks.transmitted(true,1,reply.status,reply.retries,reply.rate); managementPendingAt=elapsed;
                                }
                            }
                            // All handlers have copied any retained packet data before returning this DMA buffer.
                            unsigned returnSlot=0,publishPointer=0;if(!rxProgress.recycle(id,returnSlot,publishPointer)){rxInvalid=true;break;}
                            auto returned=static_cast<uint8_t*>(mappings[rxFree].memory->getBytesNoCopy())+returnSlot*16;uint16_t returnedId=OSSwapHostToLittleInt16(uint16_t(id));uint64_t returnedAddress=OSSwapHostToLittleInt64(mappings[rxBufferStart+bufferIndex].address);memset(returned,0,16);memcpy(returned,&returnedId,2);memcpy(returned+8,&returnedAddress,8);OSSynchronizeIO();
                            if(rxProgress.needsPublish()){write(0x460,(512U<<16)|publishPointer);rxProgress.didPublish();}
                            received = true; ++consumed;
                        }
                        rxBacklogged=rxProgress.available(rxHead);
                        if(receivePending)callbacks.flushReceive();
                        if (alivePacket && !pnvmKicked && pnvmPrepared && aliveStatus == 0xcafe && aliveLength == 152) {
                            pnvmSkuValid = OSSwapLittleToHostInt32(aliveWords[29]) == 0x61121 &&
                                           !aliveWords[30] && !aliveWords[31];
                            if (pnvmSkuValid) {
                                sc->ctrl_cfg.pnvm_cfg.pnvm_base_addr = OSSwapHostToLittleInt64(mappings[pnvmDescriptors].address);
                                sc->ctrl_cfg.pnvm_cfg.pnvm_size = OSSwapHostToLittleInt32(pnvmBytes); // native byte count, not old DW comment
                                OSSynchronizeIO();
                                write(0x24, read(0x24) | (1U << 21));
                                bool acquired = false;
                                for (unsigned int retry = 0; retry < 2500; ++retry) {
                                    uint32_t gpNow = read(0x24);
                                    if (gpNow != 0xffffffff && (gpNow & (1U << 20))) { acquired = true; break; }
                                    IODelay(10);
                                }
                                if (acquired) {
                                    write(0x444, 0xd05c04 | (3U << 24));
                                    write(0x44c, 1U << 20); // BZ UREG_DOORBELL_TO_ISR6_PNVM
                                    pnvmKicked = true;
                                } else pnvmAccessTimeout = true;
                                write(0x24, read(0x24) & ~(1U << 21));
                            }
                        }
                        if (pnvmComplete && !initSubmitted) {
                            if (initCommand < 0) break;
                            auto command = static_cast<unsigned char *>(mappings[initCommand].memory->getBytesNoCopy()) + 64;
                            command[0] = 3; command[1] = 2; command[4] = 4; command[8] = 4;
                            auto tfd = static_cast<unsigned char *>(mappings[tx].memory->getBytesNoCopy());
                            uint16_t count = OSSwapHostToLittleInt16(1), length = OSSwapHostToLittleInt16(12);
                            uint64_t address = OSSwapHostToLittleInt64(mappings[initCommand].address + 64);
                            memcpy(tfd + 2, &length, 2); memcpy(tfd + 4, &address, 8);
                            OSSynchronizeIO();
                            memcpy(tfd, &count, 2);
                            OSSynchronizeIO();
                            write(0x460, 1); // command queue0/slot0 -> producer1, matching native trace
                            initSubmitted = true;
                        }
                        if(initResponse && !phySubmitted) {
                            auto command=static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+128;
                            be201::commandHeader(*reinterpret_cast<iwl_cmd_header_wide*>(command),0x6a,0,1,28);
                            static const unsigned char payload[28]={0x18,0x0,0x33,0x0,0xff,0x3f,0x35,0x3d,0xaf,0x52,0x22,0x38,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0};
                            memcpy(command+8,payload,sizeof(payload));
                            auto tfd=static_cast<unsigned char*>(mappings[tx].memory->getBytesNoCopy())+256;
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!be201::commandTfd(*descriptor,mappings[initCommand].address+128,36)){rxInvalid=true;break;}
                            memcpy(tfd+2,reinterpret_cast<unsigned char*>(descriptor)+2,sizeof(*descriptor)-2);
                            OSSynchronizeIO();memcpy(tfd,&descriptor->num_tbs,2);OSSynchronizeIO();
                            write(0x460,2);phySubmitted=true;
                        }
                        if(phyResponse && initComplete && !nvmSubmitted){
                            if(nvmCapture<0){rxInvalid=true;break;}
                            auto command=static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+512;
                            be201::commandHeader(*reinterpret_cast<iwl_cmd_header_wide*>(command),2,0x0c,2,4);
                            memset(command+8,0,4); // native iwl_nvm_get_info reserved=0 (read-only)
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!be201::commandTfd(*descriptor,mappings[initCommand].address+512,12)){rxInvalid=true;break;}
                            auto tfd=static_cast<unsigned char*>(mappings[tx].memory->getBytesNoCopy())+512;
                            memcpy(tfd+2,reinterpret_cast<unsigned char*>(descriptor)+2,sizeof(*descriptor)-2);OSSynchronizeIO();
                            memcpy(tfd,&descriptor->num_tbs,2);OSSynchronizeIO();write(0x460,3);nvmSubmitted=true;
                        }
                        if(nvmResponse && configSubmitted==configReplied && configSubmitted<12){
                            be201::NvmInfo ni;
                            if(smemCapture<0||mccCapture<0||!be201::nvmInfo({static_cast<unsigned char*>(mappings[nvmCapture].memory->getBytesNoCopy()),nvmLength},ni)){rxInvalid=true;break;}
                            unsigned slot=3+configSubmitted;const unsigned opcodes[12]={0,0x98,0x9b,0xc8,1,4,0x77,0x0c,8,9,0x0b,0x17},groups[12]={2,1,1,1,2,4,1,1,3,3,3,5},sizes[12]={0,4,8,28,8,20,4,12,56,sizeof(be201_mac::iwl_link_config_cmd),16,36};
                            unsigned off=640+configSubmitted*64;auto command=static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+off;
                            be201::commandHeader(*reinterpret_cast<iwl_cmd_header_wide*>(command),uint8_t(opcodes[configSubmitted]),uint8_t(groups[configSubmitted]),uint16_t(slot),uint16_t(sizes[configSubmitted]));
                            memset(command+8,0,sizes[configSubmitted]);
                            if(configSubmitted==1)command[8]=ni.tx&3; // native FW/NVM antenna intersection
                            // AUX station0/LMAC0 has native zero MAC address; command payload is already zero.
                            if(configSubmitted==11){if(auxTx<0||auxByteCounts<0){rxInvalid=true;break;}be201::auxiliaryQueue(*reinterpret_cast<be201_mac::iwl_scd_queue_cfg_cmd*>(command+8),mappings[auxByteCounts].address,mappings[auxTx].address);}
                            if(configSubmitted==9){uint8_t factory[6],mac[6];bool good=be201::macAddress(read(0x38),read(0x3c),factory);if(!good)good=be201::macAddress(read(0x30),read(0x34),factory);if(!good || !bootMac.copyForFactory(factory,mac)){rxInvalid=true;break;}be201::stationLink(*reinterpret_cast<be201_mac::iwl_link_config_cmd*>(command+8),mac);}
                            if(configSubmitted==8){uint8_t factory[6],requested[6],mac[6];bool good=be201::macAddress(read(0x38),read(0x3c),factory);if(!good)good=be201::macAddress(read(0x30),read(0x34),factory);const bool hasRequest=callbacks.copyRequestedMac(requested);if(!good || !bootMac.select(factory,hasRequest?requested:nullptr) || !bootMac.copyForFactory(factory,mac)){rxInvalid=true;break;}auto &initialMac=*reinterpret_cast<be201_mac::iwl_mac_config_cmd*>(command+8);be201::stationMac(initialMac,mac);}
                            if(configSubmitted==7){command[12]=ni.tx&3;command[16]=ni.rx&3;} // native scan config v5 antennas
                            if(configSubmitted==4){command[8]=0x0a;command[12]=0xe0;command[13]=0x2e;} // integrated BZ LTR2500/lowlatency,XTAL12000
                            // Step5 defaults to native zero temperature thresholds; step6 CAM device power flags0.
                            if(configSubmitted==3){command[8]=0x5a;command[9]=0x5a;command[10]=0x10;} // native ZZ/GET_CURRENT query
                            if(configSubmitted==2){command[8]=1;command[12]=0x11;} // BT_COEX_NW/MPLUT/HIGH_BAND_RET
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<unsigned char*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!be201::commandTfd(*descriptor,mappings[initCommand].address+off,8+sizes[configSubmitted])){rxInvalid=true;break;}
                            auto tfd=static_cast<unsigned char*>(mappings[tx].memory->getBytesNoCopy())+slot*256;
                            memcpy(tfd+2,reinterpret_cast<unsigned char*>(descriptor)+2,sizeof(*descriptor)-2);OSSynchronizeIO();memcpy(tfd,&descriptor->num_tbs,2);OSSynchronizeIO();
                            write(0x460,slot+1);++configSubmitted;
                        }

                        if (configReplied==12 && !booted) {
                            uint8_t factory[6],mac[6];
                            bool macValid=be201::macAddress(read(0x38),read(0x3c),factory);
                            if(!macValid)macValid=be201::macAddress(read(0x30),read(0x34),factory);
                            macValid=macValid && bootMac.copyForFactory(factory,mac);
                            if(!macValid || !auxQueueValid || auxPointer || peerTx<0 || peerByteCounts<0 ||
                                dataTx<0 || dataByteCounts<0 || wpaArena<0 || authData<0 || postScanCommands<0) {rxInvalid=true;break;}
                            booted=true;
                            callbacks.regulatory(static_cast<uint8_t*>(mappings[mccCapture].memory->getBytesNoCopy()),mccLength,mccNotificationVersion);
                            callbacks.ready(mac,static_cast<uint8_t*>(mappings[nvmCapture].memory->getBytesNoCopy()),
                                nvmLength,{mappings[peerByteCounts].address,mappings[peerTx].address,
                                    mappings[dataByteCounts].address,mappings[dataTx].address});
                        }
                        if (booted && !commandPending && callbacks.takeCommand(commandPointer&255,workScratch.command)) {
                            commandSequence=commandPointer&255;
                            unsigned slot=commandPointer&127;
                            auto data=static_cast<uint8_t*>(mappings[postScanCommands].memory->getBytesNoCopy());
                            be201::commandHeader(*reinterpret_cast<iwl_cmd_header_wide*>(data),
                                workScratch.command.opcode,workScratch.command.group,uint16_t(commandSequence),uint16_t(workScratch.command.bytes));
                            memcpy(data+8,workScratch.command.payload,workScratch.command.bytes);
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<uint8_t*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!be201::commandTfd(*descriptor,mappings[postScanCommands].address,workScratch.command.bytes+8)){rxInvalid=true;break;}
                            auto destination=static_cast<uint8_t*>(mappings[tx].memory->getBytesNoCopy())+slot*256;
                            memcpy(destination+2,reinterpret_cast<uint8_t*>(descriptor)+2,sizeof(*descriptor)-2);
                            OSSynchronizeIO();memcpy(destination,&descriptor->num_tbs,2);OSSynchronizeIO();
                            commandPointer=(commandPointer+1)&65535;
                            write(0x460,commandPointer); commandPending=true;commandAt=elapsed;
                            // Keep queue-allocation metadata until the reply, but never a key copy.
                            if(workScratch.command.opcode!=23 || workScratch.command.group!=5)
                                be201_airport::wipe(workScratch.command.payload,sizeof(workScratch.command.payload));
                        }
                        if (booted && peerQid && !managementProgress.pending && callbacks.takeFrame(true,workScratch.frame)) {
                            unsigned logical=0,slot=0;be201_airport::TxLayout layout;
                            auto data=static_cast<uint8_t*>(mappings[authData].memory->getBytesNoCopy());
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<uint8_t*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!managementProgress.begin(logical,slot) ||
                                !be201_airport::txCommand(data,4096,workScratch.frame.data,workScratch.frame.bytes,peerQid,slot,
                                    workScratch.frame.hardwareKey,workScratch.frame.authorized,layout,workScratch.frame.highPriority) ||
                                !be201_airport::txDescriptor(*descriptor,mappings[authData].address,layout)){rxInvalid=true;break;}
                            auto counts=static_cast<uint16_t*>(mappings[peerByteCounts].memory->getBytesNoCopy());
                            counts[slot]=OSSwapHostToLittleInt16(uint16_t(workScratch.frame.bytes));
                            auto destination=static_cast<uint8_t*>(mappings[peerTx].memory->getBytesNoCopy())+slot*256;
                            memcpy(destination+2,reinterpret_cast<uint8_t*>(descriptor)+2,sizeof(*descriptor)-2);
                            OSSynchronizeIO();memcpy(destination,&descriptor->num_tbs,2);OSSynchronizeIO();
                            managementControlPending=workScratch.frame.highPriority;
                            write(0x460,(uint32_t(peerQid)<<16)|managementProgress.next);managementPendingAt=elapsed;
                            be201_airport::wipe(&workScratch.frame,sizeof(workScratch.frame));
                        }
                        unsigned batch=0;
                        unsigned txWindow=callbacks.transmitWindow();
                        if(txWindow!=1 && txWindow!=4 && txWindow!=32)txWindow=1;
                        while(booted && dataQid && networkProgress.pending<txWindow && networkProgress.canSubmit() && batch<txWindow && callbacks.takeFrame(false,workScratch.frame)) {
                            unsigned logical=0,slot=0;be201_airport::TxLayout layout;
                            if(!networkProgress.begin(logical,slot)){rxInvalid=true;break;}
                            auto data=static_cast<uint8_t*>(mappings[wpaArena].memory->getBytesNoCopy())+slot*4096;
                            auto descriptor=reinterpret_cast<iwl_tfh_tfd*>(static_cast<uint8_t*>(mappings[initCommand].memory->getBytesNoCopy())+256);
                            if(!be201_airport::txCommand(data,4096,workScratch.frame.data,workScratch.frame.bytes,dataQid,slot,
                                workScratch.frame.hardwareKey,workScratch.frame.authorized,layout,workScratch.frame.highPriority) ||
                                !be201_airport::txDescriptor(*descriptor,mappings[wpaArena].address+slot*4096,layout)){rxInvalid=true;break;}
                            auto counts=static_cast<uint16_t*>(mappings[dataByteCounts].memory->getBytesNoCopy());
                            counts[slot]=OSSwapHostToLittleInt16(uint16_t(workScratch.frame.bytes));
                            auto destination=static_cast<uint8_t*>(mappings[dataTx].memory->getBytesNoCopy())+slot*256;
                            memcpy(destination+2,reinterpret_cast<uint8_t*>(descriptor)+2,sizeof(*descriptor)-2);
                            OSSynchronizeIO();memcpy(destination,&descriptor->num_tbs,2);OSSynchronizeIO();
                            if(networkProgress.pending==1)networkPendingAt=elapsed;
                            ++batch;be201_airport::wipe(&workScratch.frame,sizeof(workScratch.frame));
                        }
                        if(batch)write(0x460,(uint32_t(dataQid)<<16)|networkProgress.next);
                        if(callbacks.stopping() || rxInvalid || (cause&((1U<<5)|(1U<<29))) || read(0x12c)==2 ||
                            (!booted && elapsed>=15000000000ULL) ||
                            (commandPending && elapsed-commandAt>=3000000000ULL) ||
                            (managementProgress.pending && elapsed-managementPendingAt>=10000000000ULL) ||
                            (networkProgress.pending && elapsed-networkPendingAt>=10000000000ULL)) {
                            XYLog("BE201-NATIVE exit cause=0x%x rx_invalid=%u booted=%u pending_command=%u opcode=%02x group=%02x\n",cause,rxInvalid,booted,commandPending,workScratch.command.opcode,workScratch.command.group);
                            XYLog("BE201-TX-AUDIT exit stop=%u command_timeout=%u management_timeout=%u data_timeout=%u pending=%u next=%u completed=%u rejected=%u ba=%u ba_reclaimed=%u window=%u\n",
                                callbacks.stopping(),commandPending && elapsed-commandAt>=3000000000ULL,
                                managementProgress.pending && elapsed-managementPendingAt>=10000000000ULL,
                                networkProgress.pending && elapsed-networkPendingAt>=10000000000ULL,
                                networkProgress.pending,networkProgress.next,networkProgress.completed,txReplyRejected,baSamples,baReclaimed,txWindow);
                            // Reuse the proven stage44 HBUS error-table reader, before reset.
                            // Read only two metadata words, only with MAC access already granted.
                            uint32_t errorGP=read(0x24);
                            if((cause&((1U<<5)|(1U<<29))) && errorGP!=0xffffffff && (errorGP&(1U<<20))){
                                auto errorID=[&](const char *name,uint32_t address){
                                    if(address<0xd0000 || address>=0x1000000-8 || (address&3))return false;
                                    write(0x40c,address);uint32_t valid=read(0x41c),id=read(0x41c);
                                    XYLog("BE201-NATIVE firmware error %s address=0x%x valid=0x%x error_id=0x%x\n",name,address,valid,id);return true;
                                };
                                errorID("UMAC",umacError);errorID("LMAC",lmacError);
                            }
                            break;
                        }
                    }
                    // Pinned mld enables fw_reset_handshake; request it while IRQs
                    // are still active, before stopping DMA/resetting the controller.
                    bool resetAck = false;unsigned resetWait = 0;
                    if (alivePacket && aliveStatus == 0xcafe) {
                        write(0x130, 3); // native CSR_DOORBELL_VECTOR RESET_HANDSHAKE
                        for (;resetWait<200;++resetWait) {
                            if ((irq->causes() | read(0x2808)) & (1U<<2)) {resetAck=true;break;}
                            IOSleep(1);
                        }
                    }
                    XYLog("BE201-NATIVE stage6 firmware reset requested=%u ACK=%u waited_ms=%u causes=0x%x\n",alivePacket&&aliveStatus==0xcafe,resetAck,resetWait,irq->causes());
                    irq->dump(start);
                    
                    XYLog("BE201-NATIVE stage1 IRQ callbacks=%u causes=0x%x\n", irq->eventCount(), irq->causes());
                    } else XYLog("BE201-NATIVE stage1 IRQ setup/arm failed; no ROM kick\n");
                    if (irq) { irq->close(); irq->release(); }
                    // BZ stop sequence from Linux: request bus-master disable and
                    // wait for STATUS bit28 before resetting / releasing DMA memory.
                    write(0x24, read(0x24) | (1U << 29));
                    bool stopped = false;
                    for (unsigned int n = 0; n < 100; ++n) {
                        uint32_t g = read(0x24);
                        if (g != 0xffffffff && (g & (1U << 28))) { stopped = true; break; }
                        IODelay(10);
                    }
                    IOSleep(20);
                    uint32_t beforeReset = read(0x24);
                    if (beforeReset != 0xffffffff) write(0x24, beforeReset | (1U << 31));
                    IOSleep(20);
                    device->configWrite16(kIOPCIConfigCommand, pc & ~4U);
                    bool pciStopped = !(device->configRead16(kIOPCIConfigCommand) & 4);
                    XYLog("BE201-NATIVE stage1 shutdown master_status=%u PCI_master_disabled=%u gp_after_reset=0x%x\n",
                          stopped, pciStopped, read(0x24));
                    if (!stopped || !pciStopped) {
                        // Leave all objects retained and PCI DMA disabled. Never unmap
                        // memory when quiescence could not be demonstrated.
                        XYLog("BE201-NATIVE stage1 shutdown unverified; retaining all DMA buffers until reboot\n");
                        map->release(); callbacks.stopped(false); return BE201NativeEngineCallbacks::Unsafe;
                    }
                    write64(0x118, 0); write64(0x120, 0); write(0x128, 0);
                    // Native gen2_apm_stop clears MAC_INIT to enter D0U, then
                    // stop_device performs another reset and retakes NIC ownership.
                    uint32_t stoppedGP = read(0x24);
                    if (stoppedGP != 0xffffffff) write(0x24, stoppedGP & ~(1U << 6));
                    uint32_t uninitializedGP = read(0x24);
                    bool d0u = uninitializedGP != 0xffffffff && !(uninitializedGP & (1U << 6));
                    if (d0u) { write(0x24, uninitializedGP | (1U << 31)); IOSleep(20); }
                    bool retaken = false;
                    if (d0u && read(0x24) != 0xffffffff && !(read(0x24) & ((1U << 7) | (1U << 31)))) {
                        write(0x000, read(0x000) | 0x00400000);
                        for (unsigned n=0;n<50;++n) { if(read(0x000)&0x00400000){retaken=true;break;} IODelay(10); }
                        write64(0x118, 0); write64(0x120, 0); write(0x128, 0);
                    }
                    XYLog("BE201-NATIVE stage5 native stop D0U=%u ownership_retaken=%u final_GP=0x%x HWIF=0x%x\n",d0u,retaken,read(0x24),read(0x000));
                    bool resetValid = d0u && retaken && read(0x24) != 0xffffffff && !(read(0x24) & ((1U << 7) | (1U << 31))) &&
                                      read(0x118) == 0 && read(0x11c) == 0 &&
                                      read(0x120) == 0 && read(0x124) == 0 && read(0x128) == 0;
                    if (!resetValid) {
                        XYLog("BE201-NATIVE stage1 reset/context-clear unverified; retaining DMA buffers, PCI DMA disabled\n");
                        map->release(); callbacks.stopped(false); return BE201NativeEngineCallbacks::Unsafe;
                    }
                    if (!dmaLife.stop(stopped, pciStopped, resetValid, true)) {
                        XYLog("BE201-NATIVE stage1 lifetime guard retains DMA mappings\n"); map->release(); callbacks.stopped(false); return BE201NativeEngineCallbacks::Unsafe;
                    }
                    // Reset and context clearing verified; preserve original PCI modes.
                    write(0x200c, vectorControl);
                    device->configWrite16(msix + 2, originalMsix);
                    device->configWrite16(kIOPCIConfigCommand, pc);
                    XYLog("BE201-NATIVE stage1 firmware stopped; context registers cleared\n");
                     // DMA/master/reset/context-address guards above all passed
                } else {
                    device->configWrite16(kIOPCIConfigCommand, pc);
                    write(0x200c, vectorControl);
                    device->configWrite16(msix + 2, originalMsix);
                    XYLog("BE201-NATIVE stage1 master/mask verification failed; ROM-start skipped\n");
                }
            } else {
                if (msix && xc != originalMsix) device->configWrite16(msix + 2, originalMsix);
                XYLog("BE201-NATIVE stage1 boot guard rejected gp=0x%x MSI=0x%x MSIX=0x%x; ROM-start skipped\n", gp, mc, xc);
            }
        } else {
            XYLog("BE201-NATIVE stage1 BAR mapping unavailable; ROM-start skipped\n");
        }
        if (map) map->release();
    }
    if (!dmaLife.release()) { XYLog("BE201-NATIVE stage1 active DMA: cleanup rejected\n"); callbacks.stopped(false); return BE201NativeEngineCallbacks::Unsafe; }
    if(postScanCommands>=0&&mappings[postScanCommands].memory)be201_airport::wipe(mappings[postScanCommands].memory->getBytesNoCopy(),unsigned(mappings[postScanCommands].length));
    while (used) {
        auto &m = mappings[--used];
        if (m.command) { m.command->clearMemoryDescriptor(); m.command->release(); }
        if (m.memory) { if (m.prepared) m.memory->complete(); m.memory->release(); }
    }
    IOFree(mappings, sizeof(be201ImageMapping) * maxMappings);
    if (mapper) mapper->release();
     // Lifetime release succeeded: firmware stopped or never started.
    XYLog("BE201-NATIVE stage1 firmware mappings released after bounded ROM test or skipped start\n");
    callbacks.stopped(true);
    return BE201NativeEngineCallbacks::Stopped;

}

// Validate Linux-working Intel BZ-B0/FM-C0 API106 before the ROM bootstrap diagnostic.

#pragma pop_macro("XYLog")
