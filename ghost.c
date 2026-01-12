#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <semaphore.h>
#include <pthread.h>
#include "defs.h"
#include "helpers.h"

#define IDLE 0
#define HAUNT 1
#define MOVE 2

// ---------------------------------------Ghost Operations----------------------------------------

/* Initialize the ghost structure.
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * 		house (in/out)	Pointer to house structure
 * Returns:	none
 */
void ghost_init(struct Ghost* ghost, struct House* house) {
	if (!ghost || !house) return;
	ghost->id = DEFAULT_GHOST_ID;							// Set default values
	ghost->boredom = 0;
	ghost->exited = false;
	const enum GhostType* ghost_types = NULL;					// Get list of all types
	int count = get_all_ghost_types(&ghost_types);			
	ghost->type = ghost_types[rand_int_threadsafe(0, count)];			// Assign random type
	ghost->room = &house->rooms[rand_int_threadsafe(0, house->room_count)];		// Ghost points to random room
	room_lock(ghost->room);								// Lock the room semaphore
	ghost->room->ghost = ghost;							// Corresponding room points to ghost
	room_unlock(ghost->room);							// Unlock the room semaphore
	log_ghost_init(ghost->id, ghost->room->name, ghost->type);
}

/* Ghost thread runs this looping function until exit.
 *
 * Params:	arg (in)	Pointer to ghost struct
 * Returns:	none
 */
void* ghost_thread(void* arg) {	
	if (!arg) return NULL;
	struct Ghost* ghost = (struct Ghost*) arg;
	while (!ghost->exited) {					// Loop until ghost exits
		ghost_take_turn(ghost);					
		struct timespec ts = {0, 5 * 1000 * 1000};		// Wait 5 milliseconds
		nanosleep(&ts, NULL);
	}
	return NULL;
}

/* Initiate the steps taken in each turn.
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * Returns:	none
 */
void ghost_take_turn(struct Ghost* ghost) {
	if (!ghost || ghost->exited) return;
	if (ghost_hunters_present(ghost)) {			// If there are hunters present, set boredom to 0
		ghost->boredom = 0;
	} else {						// Otherwise, increment the boredom by 1
		ghost->boredom += 1;				
	}
	if (ghost_check_boredom(ghost)) {			// Check if ghost should exit
		room_lock(ghost->room);			
		ghost->room->ghost = NULL;
		room_unlock(ghost->room);			
		ghost->exited = true;				// Mark ghost as exited
		log_ghost_exit(ghost->id, ghost->boredom, ghost->room->name);
		return;
	}
	int action = rand_int_threadsafe(0, 3); 		// Select a random action
	switch (action) {
		case IDLE:					// Idle
			log_ghost_idle(ghost->id, ghost->boredom, ghost->room->name);
			break;
		case HAUNT:					// Haunt
			ghost_haunt(ghost);
			break;
		case MOVE:					// Move
			ghost_move(ghost);
			break;
	}
}

/* Check if the ghost should exit due to boredom.
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * Returns:	true		If the ghost should exit
 */
bool ghost_check_boredom(struct Ghost* ghost) {
	if (!ghost) return false;
	return (ghost->boredom >= ENTITY_BOREDOM_MAX);		// Ghost is too bored
}

/* Check if there are hunters in a room.
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * Returns:	true		If the ghost should exit
 */
bool ghost_hunters_present(struct Ghost* ghost) {
	if (!ghost) return false;
	room_lock(ghost->room);					// Lock semaphore of room
	bool present = (ghost->room->hunter_count > 0);		// There is at least one hunter
	room_unlock(ghost->room);				// Unlock semaphore of room
	return present;		
}

/* Executes ghost haunting behaviour. 
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * Returns:	none
 */
void ghost_haunt(struct Ghost* ghost) {
	if (!ghost || ghost->exited) return;
	EvidenceByte type = (EvidenceByte) ghost->type;				// Create local copy of the ghost type
	EvidenceByte evidence_set[3];						// Set of all possible evidence (
	int count = 0;	
	for (int i = 0; i < 7; i++) {						// Check each of the first 7 bits
		EvidenceByte bit = 1 << i;
		if (type & bit) {						// Store matching bits in the evidence set
			evidence_set[count++] = bit;
		}
	}
	EvidenceByte evidence = evidence_set[rand_int_threadsafe(0, count)];	// Select evidence at random
	room_add_evidence(ghost->room, evidence);				// Add evidence to the room
	log_ghost_evidence(ghost->id, ghost->boredom, ghost->room->name, evidence);
}

/* Move ghost to another room, unless there are hunters present. 
 *
 * Params:	ghost (in/out)	Pointer to ghost structure
 * Returns:	none
 */
void ghost_move(struct Ghost* ghost) {
	if (!ghost) return;
	if (ghost_hunters_present(ghost)) return;				// If there are hunters present, do not move
	struct Room* src = ghost->room;						// Pointer to source room
	int index = rand_int_threadsafe(0, ghost->room->connection_count);	// Safe access, the house layout never changes after initialization
	struct Room* dst = ghost->room->connections[index];			// Pointer to random destination room
	rooms_lock(src, dst);							// Lock rooms
	src->ghost = NULL;							// Change pointers
	ghost->room = dst;
	dst->ghost = ghost;
	rooms_unlock(src, dst);							// Unlock rooms
	log_ghost_move(ghost->id, ghost->boredom, src->name, dst->name);
}

