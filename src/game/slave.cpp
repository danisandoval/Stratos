// The slave SH-2 (docs/decisions/0001: slave jobs run synchronously where they are posted).
//
// On the Saturn the master starts the slave (0x06017b28), which installs its exception vectors, reports "SLAV" in
// the mailbox at 0x202A4000 and then waits for free-running-timer input-capture interrupts. The master posts a job
// by writing its code address to the mailbox and pulsing SINIT (0x21000000); the slave calls the job (which reads
// its arguments from the words after the mailbox) and clears the mailbox. The master waits for a clear mailbox
// before posting and before using the results (0x06017bac).
//
// Here posting a job runs it at once on the port's one thread, so the mailbox is always clear when the master
// looks. The memory the slave's side writes (its vectors, the mailbox words, a job's argument copy) is written as
// the slave would, so RAM compares against the oracle see the same bytes.
#include "game/functions.h"
#include "game/hw.h"

namespace stratos::game {

namespace {

constexpr std::uint32_t kMailbox = 0x202a4000;
constexpr std::uint32_t kSlaveVbr = 0x06000400;    // the slave's vector base as the BIOS leaves it
constexpr std::uint32_t kSlaveVectors = 0x06017ce4;  // 7 exception vectors the slave installs at VBR+0x10

// The slave's side of a post: call the job, then clear the mailbox (0x06017ada-0x06017afe).
void run_slave_job(std::uint32_t job) {
    const hw::AsSlave slave;  // the job's code reads BCR1 to know it runs on the slave
    call(job);
    G<uint>(kMailbox) = 0u;
}

// 0x0601db62, the job 0x0601db20 posts: purge the slave's cache (nothing to do here) and run 0x0601978c on the
// argument copy, with the two arguments from the mailbox words.
std::uint32_t job_0601db62(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    return call(0x0601978c, G<uint>(kMailbox + 4), G<uint>(kMailbox + 8), G<uint>(kMailbox + 12));
}

}  // namespace

void register_slave_jobs(sat::Machine& m) { m.register_code(0x0601db62, &job_0601db62, "slave job 0x0601db62"); }

// 0x06017b28: start the slave SH-2 and wait for its "SLAV" report.
undefined4 f_06017b28() {
    // Master side: clear the FRT input-capture setup, enable its interrupt, point the BIOS's slave entry at the
    // slave main loop (0x06017ab0), clear the mailbox and send SMPC SSHON (0x06017a08; no slave to switch on here).
    G<ushort>(0xfffffee2) = ushort(0);
    G<ushort>(0xfffffe60) = ushort(0);
    G<byte>(0xfffffe10) = byte(1);
    G<uint>(0x06000250) = 0x06017ab0u;
    G<uint>(kMailbox) = 0u;
    // Slave side, start of 0x06017ab0: install its exception vectors; its "SLAV" report is read and cleared.
    for (std::uint32_t i = 0; i < 7; ++i) G<uint>(kSlaveVbr + 0x10 + i * 4) = G<uint>(kSlaveVectors + i * 4).get();
    G<uint>(kMailbox) = 0u;
    return 0;
}

// 0x06017b90: post a job to the slave (wait for a clear mailbox, write the job, pulse SINIT).
void f_06017b90(undefined4 job) {
    G<uint>(kMailbox) = uint(job);
    run_slave_job(job);
}

// 0x06017bac: wait for the slave to finish its job. Jobs finish when posted.
undefined4 f_06017bac() { return 0; }

// 0x0601db20: run 0x0601978c(args, a, b) on the slave when it is free (copying the 12-long argument block to
// 0x060D1BC0 first), else on the master. Returns the job address when posted.
uint f_0601db20(Ptr<undefined4> args, uint a, uint b) {
    if (G<uint>(kMailbox) != 0u) return call(0x0601978c, args.addr, a, b);
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(0x060d1bc0 + i * 4) = args[std::int32_t(i)].get();
    G<uint>(kMailbox + 4) = 0x060d1bc0u;
    G<uint>(kMailbox + 8) = a;
    G<uint>(kMailbox + 12) = b;
    G<uint>(kMailbox) = 0x0601db62u;
    run_slave_job(0x0601db62);
    return 0x0601db62;
}

}  // namespace stratos::game
