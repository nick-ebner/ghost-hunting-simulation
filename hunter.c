#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <semaphore.h>
#include <pthread.h>
#include "defs.h"
#include "helpers.h"	

// --------------------------------------RoomStack Operations-------------------------------------

/* Initialize the room stack structure.
 *
 * Params:	stack (in/out)	Pointer to roomstack structure
 * Returns:	none
 */
void roomstack_init(struct RoomStack* stack) {
	if (!stack) return;
	stack->top = NULL;
}

/* Push a new room node to the top of the room stack.
 *
 * Params:	stack (in/out)	Pointer to roomstack structure
 * 		room (in/out)	Pointer to room structure
 * Returns:	none
 */
void roomstack_push(struct RoomStack* stack, struct Room* room) {
	if (!stack || !room) return;
	struct RoomNode* node =  malloc(sizeof(struct RoomNode));	// Create heap allocation for new node
	if (!node) {							// Check for malloc error
		printf("Error: memory allocation.\n");
		exit(1);
	}
	node->room = room;						// Adjust pointers		
	node->next = stack->top;
	stack->top = node;
}

/* Pop a room from the top of the room stack.
 *
 * Params:	stack (in/out)	Pointer to roomstack structure
 * Returns:	none
 */
struct Room* roomstack_pop(struct RoomStack* stack) {
	if (!stack || !stack->top) return NULL;			// Cannot pop an empty stack
	struct RoomNode* node = stack->top;			// Points to popped node
	struct Room* room = node->room;				// Points to room of popped node
	stack->top = node->next;				// Adjust new top
	free(node);						// Free memory allocation
	return room;
}

/* Frees all heap memory used by the room stack.
 *
 * Params:	stack (in/out)	Pointer to roomstack structure
 * Returns:	none
 */
void roomstack_clean(struct RoomStack* stack) {
	if (!stack) return;
	struct RoomNode* current =  stack->top;			// Points to current node
	while (current) {						
		struct RoomNode* next = current->next;		// Points to next node
		free(current);					// Free the current node
		current = next;					// Switch to next node
	}
	stack->top = NULL;					// Nullify pointer to top node
}


// ---------------------------------------Hunter Operations---------------------------------------

/* Initialize a hunter structure.
 *
 * Params:	hunter (in/out)	Pointer to hunter structure
 * 		id (in)		Integer ID
 * 		name (in)	Name of hunter
 * 		start (in)	Pointer to room structure 
 * 		casefile (in)	Pointer to casefile
 * Returns:	none
 */
void hunter_init(struct Hunter* hunter, int id, const char* name, struct Room* start, struct CaseFile* casefile) {
	if (!hunter || !name || !start || !casefile) return;
	hunter->id = id;					// Set parameterized values
	strncpy(hunter->name, name, MAX_HUNTER_NAME-1);			
	hunter->name[MAX_HUNTER_NAME-1] = '\0';
	hunter->fear = 0;					// Set default values
	hunter->boredom = 0;
	hunter->return_to_van = false;	
	hunter->exited = false;
	hunter->exit_reason = LR_EVIDENCE;
	hunter->device = hunter_random_device();		// Set a random device
	hunter->room = start;					// Set pointers
	hunter->casefile = casefile;
	roomstack_init(&hunter->path);				// Initialize a room stack
	log_hunter_init(hunter->id, hunter->room->name, hunter->name, hunter->device);
}

/* Retrieves a random device from the van. There can be duplicates.
 *
 * Params:	none
 * Returns:	EvidenceType	A byte with only 1 bit, represents a device
 */
enum EvidenceType hunter_random_device() {
	const enum EvidenceType* evidence_types = NULL;			// Get list of all device types
	int count = get_all_evidence_types(&evidence_types);			
	return evidence_types[rand_int_threadsafe(0, count)];		// Returns random device
}

/* Hunter thread runs this looping function until exit.
 *
 * Params:	arg (in)	Pointer to hunter struct
 * Returns:	none
 */
void* hunter_thread(void* arg) {
	if (!arg) return NULL;
	struct Hunter* hunter = (struct Hunter*) arg;
	while (!hunter->exited) {					// Loop until ghost exits
		hunter_take_turn(hunter);					
		struct timespec ts = {0, 5 * 1000 * 1000};		// Wait 5 milliseconds
		nanosleep(&ts, NULL);
	}
	return NULL;
}

/* Initiate the steps taken in each turn.
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_take_turn(struct Hunter* hunter) {
	if (!hunter || hunter->exited || !hunter->room) return;
	hunter_update_stats(hunter);			// Check for ghost
	hunter_check_exit_located(hunter);		// Check for van
	if (hunter->exited || !hunter->room) return;
	hunter_check_exit_conditions(hunter);		// Check for exit conditions
	if (hunter->exited || !hunter->room) return;
	hunter_gather_evidence(hunter);			// Check for evidence
	hunter_move(hunter);				// Move
}


/* Update the hunter stats: boredom and fear.
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_update_stats(struct Hunter* hunter) {
	if (!hunter || !hunter->room) return;
	room_lock(hunter->room);					// Locks the room
	bool ghost_in_room = (hunter->room->ghost != NULL);		// Access shared resource
	room_unlock(hunter->room);					// Unlocks the room
	if (ghost_in_room) {						// Adjust local state
		hunter->boredom = 0;
		hunter->fear += 1;
	} else {
		hunter->boredom += 1;
	}
}

/* Update the hunter stats: boredom and fear.
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_check_exit_located(struct Hunter* hunter) {
	if (!hunter || !hunter->room) return;
	struct Room* room = hunter->room;
	if (!room->is_exit) return; 			// Check if room is an exit
	if (hunter->return_to_van) {			// Log return to van
		log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, false);
	}
	roomstack_clean(&hunter->path);
	hunter->return_to_van = false;
	casefile_lock(hunter->casefile);		// Lock the semaphore
	bool solved = hunter->casefile->solved;		// Check if case has been solved
	casefile_unlock(hunter->casefile);		// Unlock the semaphore
	if (solved) {					// Case solved
		hunter->exited = true;
		hunter->exit_reason = LR_EVIDENCE;	// Log reason for exit
		room_lock(room);
		log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, hunter->exit_reason);	
		room_rem_hunter(room, hunter);		// Remove hunter from the room, *caller must handle locking
		room_unlock(room);
		hunter->room = NULL;
		return;
	}
	enum EvidenceType prevDev = hunter->device;
	hunter->device = hunter_random_device();	// Swap to a random device
	log_swap(hunter->id, hunter->boredom, hunter->fear, prevDev, hunter->device);
}

/* Check if hunter left from excessive boredom or fear. 
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_check_exit_conditions(struct Hunter* hunter) {
	if (!hunter || !hunter->room) return;
	struct Room* room = hunter->room;
	if (hunter->fear >= HUNTER_FEAR_MAX) {
		hunter->exited = true;
		hunter->exit_reason = LR_AFRAID;	// Log reason for exit
		room_lock(room);
		log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, hunter->exit_reason);	
		room_rem_hunter(room, hunter);		// Remove hunter from the room, *caller must handle locking
		room_unlock(room);
		hunter->room = NULL;
		return;
	} else if (hunter->boredom >= ENTITY_BOREDOM_MAX) {
		hunter->exited = true;
		hunter->exit_reason = LR_BORED;		// Log reason for exit
		room_lock(room);	
		log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, hunter->exit_reason);	
		room_rem_hunter(room, hunter);		// Remove hunter from the room, *caller must handle locking
		room_unlock(room);
		hunter->room = NULL;
		return;
	}
}

/* Check the room for evidence using a particular device. 
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_gather_evidence(struct Hunter* hunter) {
	if (!hunter) return;
	struct Room* room = hunter->room;			
	if (room_use_device(room, hunter->device)) {			// Room contains matching evidence
		room_rem_evidence(room, hunter->device);		// Remove evidence from room
		casefile_add(hunter->casefile, hunter->device);		// Add evidence to casefile
		log_evidence(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device);
		if (!room->is_exit) {					// Return to van
			hunter->return_to_van = true;
			log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, true);
		}
		return;
	}
	if (rand_int_threadsafe(1,21) == 1) {				// 5% chance of returning to van anyways - swap devices
		hunter->return_to_van = true;
		log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, true);		
	}
}

/* Finds a pointer to the next room. 
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
struct Room* hunter_next_room(struct Hunter* hunter) {
	if (!hunter) return NULL;
	struct Room* room = hunter->room;	
	if (hunter->return_to_van) {
		return roomstack_pop(&hunter->path);				// Move to the previous room
	} else {
		int count = room->connection_count;				// Connection_count is static after initialization, no locking needed.
		if (count < 1) return NULL;
		return room->connections[rand_int_threadsafe(0, count)];	// Connections is static after initialization, no locking needed.
	}
}

/* Move hunter from one room to another. Assumes no self connections.
 *
 * Params:	hunter (in/out)	Pointer to hunter struct
 * Returns:	none
 */
void hunter_move(struct Hunter* hunter) {
	if (!hunter) return;
	struct Room* dst = hunter_next_room(hunter);
	struct Room* src = hunter->room;	
	if (!dst) return;
	rooms_lock(src, dst);					// Lock rooms
	if (dst->hunter_count >= MAX_ROOM_OCCUPANCY) {
		rooms_unlock(src, dst);				// Unlock rooms
		return;						// Full room, do nothing
	}
	room_rem_hunter(src, hunter);				// Remove hunter from source
	hunter->room = dst;					// Adjust pointer
	room_add_hunter(dst, hunter);				// Add hunter to destination
	if (!hunter->return_to_van) {				// If not returning to van, add to stack
		roomstack_push(&hunter->path, src);		
	} 
//	if (hunter->return_to_van && dst->is_exit) {		// Otherwise, if the destination is the exit, log return complete
//		log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, false);
//		roomstack_clean(&hunter->path);
//		hunter->return_to_van = false;
//	}
	log_move(hunter->id, hunter->boredom, hunter->fear, src->name, dst->name, hunter->device);
	rooms_unlock(src, dst);					// Unlock rooms
}

/* Frees all heap memory used by the hunter.
 *
 * Params:	hunter (in/out)	Pointer to hunter structure
 * Returns:	none
 */
void hunter_clean(struct Hunter* hunter) {
	if (!hunter) return;
	roomstack_clean(&hunter->path);
}

