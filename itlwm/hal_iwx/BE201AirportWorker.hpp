// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
#include <IOKit/IOCommandGate.h>
#include <kern/thread_call.h>
#include <kern/clock.h>

// Native firmware work lives outside the controller's gate. In particular, do
// not use IOLockSleep/thread_call_cancel_wait while holding that gate: RX and
// command ACK delivery need it to finish shutdown. The work callback returns
// true only after verified hardware stop; false quarantines the owner and DMA.
class BE201AirportWorker {
public:
    using Work = bool (*)(OSObject *, BE201AirportWorker *);
private:
    OSObject *owner = nullptr;
    IOCommandGate *gate = nullptr;
    thread_call_t call = nullptr;
    IOSimpleLock *lock = nullptr;
    Work work = nullptr;
    bool running = false, blocked = false, stopping = false;
    struct Completion { BE201AirportWorker *worker; bool safe; };
    static IOReturn finishedGated(OSObject *, void *argument, void *, void *, void *) {
        auto completion = static_cast<Completion *>(argument); auto self = completion->worker;
        self->blocked = !completion->safe; self->running = false;
        self->gate->commandWakeup(&self->running);
        return kIOReturnSuccess;
    }
    static void run(thread_call_param_t argument, thread_call_param_t) {
        auto self = static_cast<BE201AirportWorker *>(argument);
        OSObject *retained = self->owner;
        Completion completion{self, self->work(retained, self)};
        self->gate->runAction(finishedGated, &completion);
        // Unsafe stop deliberately keeps this retain and every live mapping.
        // Neither an unload request nor a timeout proves DMA has stopped.
        if (completion.safe) retained->release();
    }
public:
    bool bind(OSObject *context, IOCommandGate *commandGate, Work callback) {
        if (owner || !context || !commandGate || !callback) return false;
        lock = IOSimpleLockAlloc(); if (!lock) return false;
        call = thread_call_allocate(run, this);
        if (!call) { IOSimpleLockFree(lock); lock = nullptr; return false; }
        owner = context; gate = commandGate; work = callback; return true;
    }
    // Called on the controller gate; all running/blocked state changes use it.
    bool start() {
        if (!owner || running || blocked) return false;
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        stopping = false; IOSimpleLockUnlockEnableInterrupt(lock, state);
        running = true; owner->retain(); thread_call_enter(call); return true;
    }
    bool stopRequested() {
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        bool result = stopping; IOSimpleLockUnlockEnableInterrupt(lock, state); return result;
    }
    // Leave ownership intact if shutdown needs longer; caller can wait again.
    // commandSleep releases the gate so the worker's gated callbacks can finish.
    IOReturn stop(unsigned seconds = 15) {
        if (!owner) return kIOReturnNotReady;
        IOInterruptState state = IOSimpleLockLockDisableInterrupt(lock);
        stopping = true; IOSimpleLockUnlockEnableInterrupt(lock, state);
        if (running && thread_call_cancel(call)) {
            running = false; owner->release();
        }
        AbsoluteTime deadline;
        clock_interval_to_deadline(seconds, kSecondScale, reinterpret_cast<uint64_t *>(&deadline));
        while (running) {
            int result = gate->commandSleep(&running, deadline, THREAD_UNINT);
            if (running && result != THREAD_AWAKENED) return kIOReturnTimeout;
        }
        if (blocked) return kIOReturnNotPermitted;
        // The final gated completion has finished. The remaining callback tail
        // only releases its retain; joining here cannot wait on gated RX/ACK.
        // The caller retains the HAL until stop returns, preventing self-free
        // on the thread-call's release tail.
        thread_call_cancel_wait(call);
        return kIOReturnSuccess;
    }
    // Caller has stopped/joined work. thread_call_free can briefly fail after
    // the gated completion while the callback returns; never free under it.
    bool unbind() {
        if (running || blocked) return false;
        if (call && !thread_call_free(call)) return false;
        call = nullptr;
        if (lock) IOSimpleLockFree(lock);
        lock = nullptr; owner = nullptr; gate = nullptr; work = nullptr;
        return true;
    }
    bool isRunning() const { return running; }
    bool isBlocked() const { return blocked; }
};
