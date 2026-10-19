#include "itlwm/hal_iwx/BE201NativeTx.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
#include <initializer_list>
int main() {
    using namespace be201_airport;
    be201_native::iwl_tfh_tfd descriptor{};
    uint8_t frame[1600] = {}, command[1700]; TxLayout layout{}; unsigned checks = 0;
    for (unsigned header : {24U, 26U, 30U}) {
        frame[0] = header == 24 ? 8 : 0x88; frame[1] = header == 30 ? 0xc1 : 0x41;
        assert(txCommand(command, sizeof(command), frame, sizeof(frame), 7, 31, true, true, layout));
        assert(layout.headerBytes == header);
        for (uint64_t address = 0; address < 8192; ++address) {
            bool valid = !(address & 3) && (address & 4095) + layout.bodyOffset + layout.bodyBytes <= 4096;
            assert(txDescriptor(descriptor, address, layout) == valid);
            if (valid) {
                assert(descriptor.num_tbs == 3 && descriptor.tbs[0].tb_len == 20);
                assert(descriptor.tbs[1].addr == address + 20 && descriptor.tbs[1].tb_len == layout.commandBytes - 20);
                assert(descriptor.tbs[2].addr == address + layout.bodyOffset && descriptor.tbs[2].tb_len == sizeof(frame) - header);
            } else assert(descriptor.num_tbs == 0);
            ++checks;
        }
        assert(!txDescriptor(descriptor, 1ULL << 36, layout));
        assert(!txDescriptor(descriptor, (1ULL << 36) - 4, layout));
    }
    auto queue = std::make_unique<TxQueue>(); TxQueue::Frame copied{};
    assert(queue->submit(frame, sizeof(frame), true, true) == TxQueue::Rejected); queue->start();
    for (unsigned round = 0; round < 1024; ++round) {
        for (unsigned i = 0; i < TxQueue::Capacity; ++i) {
            frame[22] = uint8_t(i << 4); frame[23] = uint8_t(round);
            assert(queue->submit(frame, sizeof(frame), true, true) == TxQueue::Accepted); ++checks;
        }
        assert(queue->submit(frame, sizeof(frame), true, true) == TxQueue::Full);
        for (unsigned i = 0; i < TxQueue::Capacity; ++i) {
            assert(queue->take(copied) && copied.bytes == sizeof(frame));
            assert(copied.data[22] == uint8_t(i << 4) && copied.data[23] == uint8_t(round));
            assert(copied.hardwareKey && copied.authorized && copied.epoch == queue->currentEpoch()); checks += 3;
        }
        assert(!queue->take(copied)); assert(queue->queued() == 0);
    }
    assert(queue->submit(frame, sizeof(frame), true, true) == TxQueue::Accepted);
    auto prior = queue->currentEpoch(); queue->stop(); assert(!queue->take(copied));
    assert(queue->currentEpoch() != prior); queue->start();
    assert(queue->submit(frame, sizeof(frame), false, false) == TxQueue::Accepted);
    assert(queue->take(copied) && copied.epoch == queue->currentEpoch() && !copied.hardwareKey);
    puts("BE201 native TX DMA/queue checks passed"); printf("%u checks; all page offsets and queue wrap/backpressure/disconnect\n", checks);
}
