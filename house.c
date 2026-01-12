#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <semaphore.h>
#include <pthread.h>
#include "defs.h"
#include "helpers.h"

// --------------------------------------CaseFile Operations--------------------------------------

/* Initialize the casefile structure.
 *
 * Params:	casefile (in/out)	Pointer to casefile structure
 * Returns:	none
 */
void casefile_init(struct CaseFile* casefile) {
	if (!casefile) return;
	casefile->collected = 0;				// Set default values for collected and solved
	casefile->solved = false;	
	if (sem_init(&casefile->mutex, 0, 1) < 0) {		// Initialize the semaphore, since the casefile will be accessed by multiple threads.
		printf("Error: on semaphore init.\n");		// Handle possible errors
		exit(1);
	}
}

/* Add evidence to the casefile.
 *
 * Params:	casefile (in/out)	Pointer to casefile structure
 *		evidence (in)		EvidenceByte containing 1 bit which represents the new data
 * Returns:	none
 */
void casefile_add(struct CaseFile* casefile, EvidenceByte evidence) {
	if (!casefile) return;
	casefile_lock(casefile);						// Lock the semaphore
	casefile->collected |= evidence;					// Add the new evidence to the casefile
	casefile->solved = evidence_is_valid_ghost(casefile->collected);	// Check if the casefile has 3 unique bits	
	casefile_unlock(casefile);						// Unlock the semaphore
}

/* Lock the semaphore of a casefile.
 *
 * Params:	casefile (in/out)	Pointer to a casefile structure
 * Returns:	none
 */
void casefile_lock(struct CaseFile* casefile) {
	if (!casefile) return;
	if (sem_wait(&casefile->mutex) < 0) {			// Lock the semaphore
		printf("Error: on semaphore wait.\n");
		exit(1);
	}
}

/* Unlock the semaphore of a casefile.
 *
 * Params:	casefile (in/out)	Pointer to a casefile structure
 * Returns:	none
 */
void casefile_unlock(struct CaseFile* casefile) {
	if (!casefile) return;	
	if (sem_post(&casefile->mutex) < 0) {			// Unlock the semaphore
		printf("Error: on semaphore post.\n");
		exit(1);
	}
}

/* Eliminate the semaphore within the casefile structure. Only call after all threads have been joined.
 *
 * Params:	casefile (in/out)	Pointer to casefile structure
 * Returns:	none
 */
void casefile_clean(struct CaseFile* casefile) {
	if (!casefile) return;
	if (sem_destroy(&casefile->mutex) < 0) {				// Destroy the semaphore
		printf("Error: on semaphore destroy.\n");
		exit(1);
	}
}


// ----------------------------------------Room Operations----------------------------------------

/* Initialize the room structure.
 *
 * Params:	room (in/out)	Pointer to room structure
 *		name (in)	Name of room
 *		is_exit (in)	Marks the exit or 'van'
 * Returns:	none
 */
void room_init(struct Room* room, const char* name, bool is_exit) {
	if (!room || !name) return;
	strncpy(room->name, name, MAX_ROOM_NAME-1);		// Set parameterized values
	room->name[MAX_ROOM_NAME-1] = '\0';
	room->is_exit = is_exit;
	room->evidence = 0;					// Set default values - all pointers should be made NULL
	room->ghost = NULL;					
	for (int i = 0; i < MAX_CONNECTIONS; i++) {
		room->connections[i] = NULL;
	}
	for (int i = 0; i < MAX_ROOM_OCCUPANCY; i++) {
		room->hunters[i] = NULL;
	}
	room->connection_count = 0;
	room->hunter_count = 0;
	if (sem_init(&room->mutex, 0, 1) < 0) {			// Initialize the semaphore, since each room will be accessed by multiple threads.
		printf("Error: on semaphore init.\n");		// Handle possible errors
		exit(1);
	}
}

/* Add evidence to the room.
 *
 * Params:	room (in/out)	Pointer to room structure
 *		evidence (in)	EvidenceByte with 1-bit representing a distinct type of evidence
 * Returns:	none
 */
void room_add_evidence(struct Room* room, EvidenceByte evidence) {
	if (!room || evidence == 0) return;
	room_lock(room);			// Lock the semaphore
	room->evidence |= evidence;		// Add trace of evidence to the room
	room_unlock(room);			// Unlock the semaphore
}

/* Remove evidence from the room.
 *
 * Params:	room (in/out)	Pointer to room structure
 *		evidence (in)	EvidenceByte with 1-bit representing a distinct type of evidence
 * Returns:	none
 */
void room_rem_evidence(struct Room* room, EvidenceByte evidence) {
	if (!room || evidence == 0) return;
	room_lock(room);			// Lock the semaphore
	room->evidence &= ~evidence;		// Remove trace of evidence from the room
	room_unlock(room);			// Unlock the semaphore
}

/* Add a hunter to the room. Caller MUST handle semaphore locking. Does not check room capacity, hunter_move handles overflow prevention.
 *
 * Params:	room (in/out)		Pointer to room structure
 *		hunter (in/out)		Pointer to hunter structure
 * Returns:	none
 */
void room_add_hunter(struct Room* room, struct Hunter* hunter) {
	if (!room || !hunter) return;
	room->hunters[room->hunter_count] = hunter;		// Add pointer to array
	room->hunter_count++;					// Increment the count
	hunter->room = room;					// Hunter points to new room
}

/* Remove a hunter from the room. Caller MUST handle semaphore locking.
 *
 * Params:	room (in/out)		Pointer to room structure
 *		hunter (in/out)		Pointer to hunter structure
 * Returns:	none
 */
void room_rem_hunter(struct Room* room, struct Hunter* hunter) {
	if (!room || !hunter) return;
	int count = room->hunter_count;				// Local copy of the array size
	int index = -1;						// Locate the index
	for (int i = 0; i < count; i++) {
		if (room->hunters[i] == hunter) {
			index = i;
			break;
		}
	}
	if (index == -1) return;				// No index found
	for (int j = index; j < count-1; j++) {			// Shift elements left, overwrite the pointer to be removed
		room->hunters[j] = room->hunters[j+1];
	}
	room->hunters[count-1] = NULL;				// Set the duplicate pointer to NULL
	room->hunter_count--;					// Decrement the count
	hunter->room = NULL;					// Hunter points to null room
}

/* Scan the room for evidence using a particular device.
 *
 * Params:	room (in/out)	Pointer to room structure
 *		device (in)	EvidenceByte with 1-bit representing a device which can read a distinct type of evidence
 * Returns:	true		If there is corresponding evidence within the room.
 */
bool room_use_device(struct Room* room, enum EvidenceType device) {
	if (!room) return false;
	room_lock(room);					// Lock the semaphore
	EvidenceByte evidence = room->evidence;
	room_unlock(room);					// Unlock the semaphore
	return (evidence & device) != 0;			// Check if device type matches evidence
}

/* Connect two rooms together - assumes rooms have not already been connected.
 *
 * Params:	a (in/out)	Pointer to a room structure
 * 		b (in/out)	Pointer to another room structure
 * Returns:	none
 */
void room_connect(struct Room* a, struct Room* b) {
	if (!a || !b) return;
	rooms_lock(a, b);					// Lock both rooms in a particular order
	if (a->connection_count >= MAX_CONNECTIONS || b->connection_count >= MAX_CONNECTIONS) {		// Check if rooms exceed connection limit
		rooms_unlock(a, b);				// Unlock both rooms in a reserved order
		return;	
	}
	a->connections[a->connection_count] = b;		// Set bidrectional connection
	b->connections[b->connection_count] = a;
	a->connection_count++;					// Increment the connection counts
	b->connection_count++;
	rooms_unlock(a, b);					// Unlock both rooms in a reserved order
}

/* Lock the semaphore of a room.
 *
 * Params:	room (in/out)	Pointer to a room structure
 * Returns:	none
 */
void room_lock(struct Room* room) {
	if (!room) return;
	if (sem_wait(&room->mutex) < 0) {			// Lock the semaphore
		printf("Error: on semaphore wait.\n");
		exit(1);
	}
}

/* Unlock the semaphore of a room.
 *
 * Params:	room (in/out)	Pointer to a room structure
 * Returns:	none
 */
void room_unlock(struct Room* room) {
	if (!room) return;	
	if (sem_post(&room->mutex) < 0) {			// Unlock the semaphore
		printf("Error: on semaphore post.\n");
		exit(1);
	}
}

/* Lock the semaphores of two rooms. Lowest memory address is locked first.
 *
 * Params:	a (in/out)	Pointer to a room structure
 * 		b (in/out)	Pointer to another room structure
 * Returns:	none
 */
void rooms_lock(struct Room* a, struct Room* b) {
	if (!a || !b) return;
	struct Room* low = (a < b) ? a : b;			// Determine lower/higher memory address
	struct Room* high = (a < b) ? b : a;
	if (sem_wait(&low->mutex) < 0) {			// Lock the low semaphore
		printf("Error: on semaphore wait.\n");
		exit(1);
	}
	if (sem_wait(&high->mutex) < 0) {			// Lock the high semaphore
		printf("Error: on semaphore wait.\n");
		exit(1);
	}
}

/* Unlock the semaphores of two rooms. Highest memory address is unlocked first.
 *
 * Params:	a (in/out)	Pointer to a room structure
 * 		b (in/out)	Pointer to another room structure
 * Returns:	none
 */
void rooms_unlock(struct Room* a, struct Room* b) {
	if (!a || !b) return;	
	struct Room* low = (a < b) ? a : b;			// Determine lower/higher memory address
	struct Room* high = (a < b) ? b : a;
	if (sem_post(&high->mutex) < 0) {			// Unlock the high semaphore
		printf("Error: on semaphore post.\n");
		exit(1);
	}
	if (sem_post(&low->mutex) < 0) {			// Unlock the low semaphore
		printf("Error: on semaphore post.\n");
		exit(1);
	}
}

/* Eliminate the semaphore within the room. Only call after all threads have been joined.
 *
 * Params:	room (in/out)	Pointer to room structure
 * Returns:	none
 */
void room_clean(struct Room* room) {
	if (!room) return;
	if (sem_destroy(&room->mutex) < 0) {			// Destroy the semaphore
		printf("Error: on semaphore destroy.\n");
		exit(1);
	}
}


// ----------------------------------------House Operations---------------------------------------

/* Initialize the house structure.
 *
 * Params:	house (in/out)	Pointer to house structure
 * Returns:	none
 */
void house_init(struct House* house) {
	if (!house) return;
	casefile_init(&house->casefile);	// Casefile	
	collection_init(&house->hunters);	// Hunters
	house_populate_rooms(house);		// Rooms, starting_room, room_count
	ghost_init(&house->ghost, house);	// Ghost, this is initialized last since the ghost will immediately populate a room
}

/* Populate the house with a specified pattern of connected rooms.
 *
 * Params:	house (in/out)		Pointer to house structure 
 * Returns:	none
 */
void house_populate_rooms(struct House* house) {
	house->room_count = 13;		    			// Willow House layout from Phasmaphobia
	room_init(house->rooms+0, "Van", true);
	room_init(house->rooms+1, "Hallway", false);
	room_init(house->rooms+2, "Master Bedroom", false);
	room_init(house->rooms+3, "Boy's Bedroom", false);
	room_init(house->rooms+4, "Bathroom", false);
	room_init(house->rooms+5, "Basement", false);
	room_init(house->rooms+6, "Basement Hallway", false);
	room_init(house->rooms+7, "Right Storage Room", false);
	room_init(house->rooms+8, "Left Storage Room", false);
	room_init(house->rooms+9, "Kitchen", false);
	room_init(house->rooms+10, "Living Room", false);
	room_init(house->rooms+11, "Garage", false);
	room_init(house->rooms+12, "Utility Room", false);
	room_connect(house->rooms+0, house->rooms+1);    	// Van - Hallway
	room_connect(house->rooms+1, house->rooms+2);    	// Hallway - Master Bedroom
	room_connect(house->rooms+1, house->rooms+3);    	// Hallway - Boy's Bedroom
	room_connect(house->rooms+1, house->rooms+4);    	// Hallway - Bathroom
	room_connect(house->rooms+1, house->rooms+9);    	// Hallway - Kitchen
	room_connect(house->rooms+1, house->rooms+5);    	// Hallway - Basement
	room_connect(house->rooms+5, house->rooms+6);    	// Basement - Basement Hallway
	room_connect(house->rooms+6, house->rooms+7);    	// Basement Hallway - Right Storage Room
	room_connect(house->rooms+6, house->rooms+8);    	// Basement Hallway - Left Storage Room
	room_connect(house->rooms+9, house->rooms+10);   	// Kitchen - Living Room
	room_connect(house->rooms+9, house->rooms+11);   	// Kitchen - Garage
	room_connect(house->rooms+11, house->rooms+12);  	// Garage - Utility Room
	house->starting_room = house->rooms; 			// Van is at index 0
}

/* Add new hunter to the dynamic array.
 *
 * Params:	house (in/out)	Pointer to house structure
 *		hunter (in)	A hunter structure
 * Returns:	none
 */
void house_add_hunter(struct House* house, struct Hunter hunter) {
	if (!house) return;
	collection_append(&house->hunters, hunter);			// Call collection sub operation, which also handles resize
}

/* Free memory allocation and destroys semaphores. Only call after all threads have been joined.
 *
 * Params:	house (in/out)	Pointer to house structure
 * Returns:	none
 */
void house_clean(struct House* house) {
	if (!house) return;
	for (int i = 0; i < house->room_count; i++) {			// Clean each room in the array (destroy semaphore)
		room_clean(&house->rooms[i]);
	}
	casefile_clean(&house->casefile);				// Clean the casefile (destroy semaphore)
	for (int i = 0; i < house->hunters.count; i++) {		// Clean each hunter (free memory allocation of RoomStack)
		hunter_clean(&house->hunters.data[i]);
	}
	collection_clean(&house->hunters);				// Clean the collection of hunters (free memory allocation of dynamic array)
}


// -------------------------------------Collection Operations-------------------------------------

/* Initialize the hunters collection.
 *
 * Params:	collection (in/out)	Pointer to collection structure
 * Returns:	none
 */
void collection_init(struct Collection* collection) {
	if (!collection) return;
	collection->count = 0;								// Set default values
	collection->capacity = 1;
	collection->data = malloc(sizeof(struct Hunter) * collection->capacity);	// Create heap allocation for dynamic array
	if (!collection->data) {							// Check for malloc error
		printf("Error: memory allocation.\n");
		exit(1);
	}
}

/* Append a hunter to the collection.
 *
 * Params:	collection (in/out)	Pointer to collection structure
 * 		hunter (int)		A hunter structure
 * Returns:	none
 */
void collection_append(struct Collection* collection, struct Hunter hunter) {
	if (!collection) return;
	if (collection->count >= collection->capacity) {		// Resize the dynamic array
		collection_resize(collection);
	}
	collection->data[collection->count] = hunter;			// Copy the hunter into the array
	collection->count++;
}

/* Resize the dynamic array. Double the capacity.
 *
 * Params:	collection (in/out)	Pointer to collection structure
 * Returns:	none
 */
void collection_resize(struct Collection* collection) {
	if (!collection) return;
	int capacity = collection->capacity * 2;						// Double the capacity
	struct Hunter* data = realloc(collection->data, sizeof(struct Hunter) * capacity);	// Resize heap allocation for dynamic array
	if (!data) {										// Check for realloc error
		printf("Error: memory allocation.\n");
		exit(1);
	}
	collection->data = data;					// Update pointers
	collection->capacity = capacity;
}

/* Free the memory allocation used by the hunters collection.
 *
 * Params:	collection (in/out)	Pointer to collection structure
 * Returns:	none
 */
void collection_clean(struct Collection* collection) {
	if (!collection) return;
	free(collection->data);					// Free the heap allocation
	collection->data = NULL;
}

