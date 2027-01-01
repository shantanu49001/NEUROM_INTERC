/*
 * VIRTUAL CHANNEL INITIALIZATION AND QUEUE OPERATIONS
 *
 * 
 * Verify initialization, enqueue, peek, capacity checking and pop operations of the production InputVCs implementation.
 */

 //c model design include.
#include "input_vcs.h" 

// Generate an arbitrary unsigned integer for symbolic testing.
extern unsigned int nondet_uint(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);

int main(void)
{
    //c model initialisation.
    InputVCs vcs;
    GlobalConfig cfg = {0};
    Event event = {0};
    QueueItem *head;

    // Generate a symbolic injection-buffer depth.
    unsigned int depth = nondet_uint();

    //esbmc constraint.
    __ESBMC_assume(depth >= 1 && depth <= MAX_INJ_DEPTH);

    // Set the capacity of regular virtual channels to four entries.
    cfg.vc_depth = 4;
    cfg.injection_depth = depth;

    // Initialize all virtual channels using the production initialization function.
    input_vcs_init(&vcs, &cfg);

    // Generate a symbolic event ID to check whether enqueue preserves it.
    event.id = nondet_uint();
    event.type = EVENT_SPIKE;
    event.src = 0;
    event.dest = 1;
    event.payload = 0x1234u;

    // PROPERTY 1: Verify that all virtual channels are empty after initialization.
    __ESBMC_assert(input_vcs_occupancy(&vcs) == 0,"VC-C-01: initialized VCs are empty");
    // PROPERTY 2: Insert the event into the local spike virtual channel and verify success.
    __ESBMC_assert(input_vcs_enqueue( &vcs,EVENT_SPIKE, PORT_LOCAL,  &event),  "VC-C-01: first enqueue into an empty VC succeeds");

    // Read the first queued event without removing it.
    head = input_vcs_peek(&vcs,EVENT_SPIKE,PORT_LOCAL); 

    // PROPERTY 3: Verify that peek returns a valid pointer.
    __ESBMC_assert( head != NULL,"VC-C-01: enqueued event is readable");

    // PROPERTY 4: Verify that the queued event retains its original ID.
    __ESBMC_assert(head->event.id == event.id,"VC-C-01: event ID is preserved by enqueue");

    // PROPERTY 5: Verify that exactly one event is present after enqueue.
    __ESBMC_assert(vcs.vc[EVENT_SPIKE][PORT_LOCAL].count == 1, "VC-C-01: occupancy increments exactly once");

    // Execute the full-queue checks only when the configured injection depth is one.
    if (depth == 1)
    {
        // PROPERTY 6: Verify that the depth-one VC has no free space after enqueue.
__ESBMC_assert( !input_vcs_has_space(&vcs,EVENT_SPIKE, PORT_LOCAL), "VC-C-01: depth-one VC is full after one enqueue");

        // PROPERTY 7: Attempt another enqueue and verify that the full VC rejects it.
__ESBMC_assert(!input_vcs_enqueue( &vcs,EVENT_SPIKE, PORT_LOCAL,&event),"VC-C-01: full VC rejects another enqueue");

        // PROPERTY 8: Verify that the rejected enqueue does not change occupancy.
__ESBMC_assert(vcs.vc[EVENT_SPIKE][PORT_LOCAL].count == 1,"VC-C-01: rejected enqueue does not change occupancy");
}

    // Remove the queued event from the selected virtual channel.
    input_vcs_pop(&vcs,EVENT_SPIKE,PORT_LOCAL); 

    // PROPERTY 9: Verify that popping the only event makes the VC empty.
__ESBMC_assert(vcs.vc[EVENT_SPIKE][PORT_LOCAL].count == 0,"VC-C-01: pop removes exactly one event");

    // Finish the harness after checking all properties.
    return 0;
}