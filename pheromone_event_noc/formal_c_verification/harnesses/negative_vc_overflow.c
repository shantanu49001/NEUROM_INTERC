
/*
 *  [VC overflow detection]
 Virtual Channel (VC) implementation rejects
 * a new event when the VC is already full.
 *
 * intentionally run against a FAULTY version of input_vcs.c, where the queue-full protection has been removed.
 *
 * Expected ESBMC result:
 * VERIFICATION FAILED
 *
 * 
 * The faulty implementation may accept an event even though
 * the VC has no free storage location.
 */

// Includes VC structures, event definitions and queue function declarations.
#include "input_vcs.h" //=> c model design functions inclde



// ESBMC assertion function.
extern void __ESBMC_assert(_Bool, const char *);

int main(void)
{
    // zero-sized the input virtual-channel structure.
    InputVCs vcs = {0};
    // Creates an event with all fields initially set to zero.
    Event event = {0};

    // Pointer to the local spike-input virtual channel.
    VirtualChannel *vc = &vcs.vc[EVENT_SPIKE][PORT_LOCAL];

    // enqueue operation succeeds or fails.
    bool accepted;

    // Sets the VC capacity to one event, Sets occupancy to one, making the VC full,  queue head index to zero.
    vc->depth = 1;
    vc->count = 1;
    vc->head = 0;

    // creete he spke evnt
    event.type = EVENT_SPIKE;
    event.id = 2;

    // Calls the actual production enqueue function on the full VC.
    accepted = input_vcs_enqueue(
        &vcs,
        EVENT_SPIKE,
        PORT_LOCAL,
        &event);

    // Checks that enqueue is rejected and occupancy remains unchanged.
    __ESBMC_assert(
        !accepted && vc->count == 1,
        "MUTANT-CHECK: enqueue into a full VC must be rejected without overflow");

    // Ends the verification harness.
    return 0;
}
