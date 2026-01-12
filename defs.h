#ifndef DEFS_H
#define DEFS_H

#include <stdbool.h>
#include <semaphore.h>
#include <pthread.h>

#define MAX_ROOM_NAME 64
#define MAX_HUNTER_NAME 64
#define MAX_ROOMS 24
#define MAX_ROOM_OCCUPANCY 8
#define MAX_CONNECTIONS 8
#define ENTITY_BOREDOM_MAX 15
#define HUNTER_FEAR_MAX 15
#define DEFAULT_GHOST_ID 68057


// --------------------------ENUMERATORS & TYPE DEFINITIONS--------------------------

typedef unsigned char EvidenceByte;

enum LogReason {
    LR_EVIDENCE = 0,
    LR_BORED = 1,
    LR_AFRAID = 2
};

enum EvidenceType {
    EV_EMF          = 1 << 0,
    EV_ORBS         = 1 << 1,
    EV_RADIO        = 1 << 2,
    EV_TEMPERATURE  = 1 << 3,
    EV_FINGERPRINTS = 1 << 4,
    EV_WRITING      = 1 << 5,
    EV_INFRARED     = 1 << 6,
};

enum GhostType {
    GH_POLTERGEIST  = EV_FINGERPRINTS | EV_TEMPERATURE | EV_WRITING,
    GH_THE_MIMIC    = EV_FINGERPRINTS | EV_TEMPERATURE | EV_RADIO,
    GH_HANTU        = EV_FINGERPRINTS | EV_TEMPERATURE | EV_ORBS,
    GH_JINN         = EV_FINGERPRINTS | EV_TEMPERATURE | EV_EMF,
    GH_PHANTOM      = EV_FINGERPRINTS | EV_INFRARED    | EV_RADIO,
    GH_BANSHEE      = EV_FINGERPRINTS | EV_INFRARED    | EV_ORBS,
    GH_GORYO        = EV_FINGERPRINTS | EV_INFRARED    | EV_EMF,
    GH_BULLIES      = EV_FINGERPRINTS | EV_WRITING     | EV_RADIO,
    GH_MYLING       = EV_FINGERPRINTS | EV_WRITING     | EV_EMF,
    GH_OBAKE        = EV_FINGERPRINTS | EV_ORBS        | EV_EMF,
    GH_YUREI        = EV_TEMPERATURE  | EV_INFRARED    | EV_ORBS,
    GH_ONI          = EV_TEMPERATURE  | EV_INFRARED    | EV_EMF,
    GH_MOROI        = EV_TEMPERATURE  | EV_WRITING     | EV_RADIO,
    GH_REVENANT     = EV_TEMPERATURE  | EV_WRITING     | EV_ORBS,
    GH_SHADE        = EV_TEMPERATURE  | EV_WRITING     | EV_EMF,
    GH_ONRYO        = EV_TEMPERATURE  | EV_RADIO       | EV_ORBS,
    GH_THE_TWINS    = EV_TEMPERATURE  | EV_RADIO       | EV_EMF,
    GH_DEOGEN       = EV_INFRARED     | EV_WRITING     | EV_RADIO,
    GH_THAYE        = EV_INFRARED     | EV_WRITING     | EV_ORBS,
    GH_YOKAI        = EV_INFRARED     | EV_RADIO       | EV_ORBS,
    GH_WRAITH       = EV_INFRARED     | EV_RADIO       | EV_EMF,
    GH_RAIJU        = EV_INFRARED     | EV_ORBS        | EV_EMF,
    GH_MARE         = EV_WRITING      | EV_RADIO       | EV_ORBS,
    GH_SPIRIT       = EV_WRITING      | EV_RADIO       | EV_EMF,
};


// ----------------------------------DATA STRUCTURES---------------------------------

// Forward declarations
struct Ghost;
struct Room;
struct Hunter;

// (1) CASEFILE	
struct CaseFile {
	EvidenceByte collected;		// Union of all the data collected by hunters
	bool         solved;    	// True, if the evidence matches a ghost type
	sem_t        mutex;   		// Prevents simultaneous access of a resource by different threads
};

// (2) COLLECTION
struct Collection {
	struct Hunter* data;		// Dynamic array of hunters (heap allocated)
	int count;			// Current number of hunters
	int capacity;			// Current max hunters
};

// (3) GHOST	
struct Ghost {		
	int id;				// Unique ID for each ghost
	enum GhostType type;		// Randomly assigned 3-bit combination to indicate ghost type
	int boredom;			// Exit when boredom exceeds 15
	bool exited;			// Indicates if Ghost has left simulation
	struct Room* room;		// Current room
};

// (4) ROOM
struct Room {
	char name[MAX_ROOM_NAME];	
	bool is_exit;					// Identifies the exit room
	EvidenceByte evidence;				// Initalizes to '00000000', different evidence types are bitwise-OR with this value
	struct Ghost* ghost;				// Points to ghost struct, null if none
	struct Room* connections[MAX_CONNECTIONS];	// Points to adjacent rooms
	struct Hunter* hunters[MAX_ROOM_OCCUPANCY];	// Points to present hunters
	int connection_count;
	int hunter_count;
	sem_t mutex;					// Prevent simultaneous access of a resource by different threads
};

// (5) HOUSE
struct House {
	struct Ghost ghost;
	struct CaseFile casefile;
	struct Room* starting_room;	// Indicates the exit room
	struct Room rooms[MAX_ROOMS];	// Static array of rooms (stack allocated)
	int room_count;
	struct Collection hunters;	// Dynamic array of hunters (heap allocated)
};

// (6) ROOM NODE
struct RoomNode {
	struct Room* room;		// Points to room
	struct RoomNode* next;		// Points to next node
};

// (7) ROOM STACK 
struct RoomStack {
	struct RoomNode* top;		// Points to the top of the stack 
};

// (8) HUNTER	
struct Hunter {
	int id;
	char name[MAX_HUNTER_NAME];
	int fear;	
	int boredom;
	bool return_to_van;		// Indicates Hunter is returning to the van
	enum EvidenceType device;	// Indicates which evidence type can be accessed
	struct Room* room;		// Points to room
	struct CaseFile* casefile;	// Points to casefile
	struct RoomStack path;		// Stack of traversed rooms (heap allocated)
	bool exited;			// Indicates Hunter has left 
	enum LogReason exit_reason;
};


// ----------------------------------METHOD HEADERS----------------------------------

// ----------------------------------------
//         IMPLEMENTED IN HOUSE.C
// ----------------------------------------

// CaseFile Operations
void casefile_init(struct CaseFile* casefile);					// Initializes the CaseFile struct
void casefile_add(struct CaseFile* casefile, EvidenceByte evidence);		// Adds to the casefile
void casefile_lock(struct CaseFile* casefile);					// Locks the semaphore of a casefile
void casefile_unlock(struct CaseFile* casefile);				// Unlocks the semaphore of a casefile
void casefile_clean(struct CaseFile* casefile);					// Destroys semaphore

// Room Operations
void room_init(struct Room* room, const char* name, bool is_exit);		// Initializes the Room struct
void room_add_evidence(struct Room* room, EvidenceByte evidence);		// Adds evidence to room
void room_rem_evidence(struct Room* room, EvidenceByte evidence);		// Removes evidence bit from room
void room_add_hunter(struct Room* room, struct Hunter* hunter);			// Adds hunter to room
void room_rem_hunter(struct Room* room, struct Hunter* hunter);			// Removes hunter from room
bool room_use_device(struct Room* room, enum EvidenceType device);		// Uses device in room
void room_connect(struct Room* a, struct Room* b); 				// Connects two rooms 
void room_lock(struct Room* room);						// Locks the semaphore of a room
void room_unlock(struct Room* room);						// Unlocks the semaphore of a room
void rooms_lock(struct Room* a, struct Room* b);				// Locks the semaphores of two rooms
void rooms_unlock(struct Room* a, struct Room* b);				// Unlocks the semaphores of two rooms
void room_clean(struct Room* room);						// Destroys semaphore

// House Operations
void house_init(struct House* house);						// Initializes the House struct
void house_populate_rooms(struct House* house);					// Populates the rooms
void house_add_hunter(struct House* house, struct Hunter hunter);		// Adds hunter to dynamic array
void house_clean(struct House* house);						// Frees memory allocation and destroys semaphores

// Collection Operations
void collection_init(struct Collection* collection);				// Initialize the Collection struct
void collection_append(struct Collection* collection, struct Hunter hunter);	// Append a new hunter
void collection_resize(struct Collection* collection);				// Doubles size of dynamic array
void collection_clean(struct Collection* collection);				// Frees memory allocation

// ----------------------------------------
//         IMPLEMENTED IN GHOST.C
// ----------------------------------------

// Ghost Operations
void ghost_init(struct Ghost* ghost, struct House* house);			// Initialize the ghost structure
void* ghost_thread(void* arg);							// Handles multithreading
void ghost_take_turn(struct Ghost* ghost);					// Wraps ghost behaviour
void ghost_haunt(struct Ghost* ghost);						// Haunt action
void ghost_move(struct Ghost* ghost);						// Move action
bool ghost_hunters_present(struct Ghost* ghost);				// Checks if hunters are present within a room
bool ghost_check_boredom(struct Ghost* ghost);					// Checks local state of ghost 


// ----------------------------------------
//        IMPLEMENTED IN HUNTER.C
// ----------------------------------------


// RoomStack Operations 
void roomstack_init(struct RoomStack* stack);					// Initializes the RoomStack struct
void roomstack_push(struct RoomStack* stack, struct Room* room);		// Pushes to stack
struct Room* roomstack_pop(struct RoomStack* stack);				// Pops from stack
void roomstack_clean(struct RoomStack* stack);					// Frees memory allocation of each node


// Hunter Operations
void hunter_init(struct Hunter* hunter, int id, const char* name, struct Room* start, struct CaseFile* casefile);	// Initializes the Hunter struct
enum EvidenceType hunter_random_device();					// Gets a random device
void* hunter_thread(void* arg);							// Handles multithreading
void hunter_take_turn(struct Hunter* hunter);					// Wraps hunter behaviour
void hunter_update_stats(struct Hunter* hunter);				// Updates local state of hunter
void hunter_check_exit_located(struct Hunter* hunter);				// Checks if the van has been located, handles appropriate logic
void hunter_check_exit_conditions(struct Hunter* hunter);			// Checks if the hunter must leave
void hunter_gather_evidence(struct Hunter* hunter);				// Collects evidence from a room
struct Room* hunter_next_room(struct Hunter* hunter);				// Determines next room to traverse
void hunter_move(struct Hunter* hunter);					// Traverses to specified room
void hunter_clean(struct Hunter* hunter);					// Frees memory allocation for RoomStack

#endif // DEFS_H
