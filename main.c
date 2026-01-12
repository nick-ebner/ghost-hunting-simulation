#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "defs.h"
#include "helpers.h"

int main() {
	struct House house;						// Initialize the house, handles ghost init and room population internally
	house_init(&house);	
	
	printf("==============================================\n");	// Banner for readability
	printf("Willow House Investigation\n");
	printf("==============================================\n");
	
	printf("Enter hunters one at a time. Type 'done' as the name to finish.\n");	// Menu explanation
	
	char name[MAX_HUNTER_NAME];
	int id;
	while (1) {
		printf("Enter hunter name (max 63 characters) or 'done' to finish: ");	// Input hunter name
		if (!fgets(name, MAX_HUNTER_NAME, stdin)) break;			// Validate
		name[strcspn(name, "\n")] = '\0';					// Remove '\n'
		if (strcmp(name, "done") == 0) break;					// Check if exit condition
		printf("Enter hunter ID (integer): ");					// Input hunter ID
		if (scanf("%d", &id) != 1) {						// Validate integer
			printf("Invalid ID. Please try again!\n");
			while (getchar() != '\n');					// Flush carriage after incorrect input
			continue;
		}
		while (getchar() != '\n');						// Flush carriage after input
		struct Hunter hunter;							// Initialize the hunter
		hunter_init(&hunter, id, name, house.starting_room, &house.casefile);
		house_add_hunter(&house, hunter);					// Add hunter to house collection
	}
	
	if (house.hunters.count == 0) {							// Check if there are no hunters 
		printf("\nNo hunters have entered. Exiting simulation...\n\n");
		return 0;
	}
	
	printf("\nStarting simulation...\n\n");							// Start the simulation
	pthread_t ghost_thread_id;								// Create the ghost thread
	if (pthread_create(&ghost_thread_id, NULL, ghost_thread, &house.ghost) != 0) {		
		printf("Error: on thread create.\n");
		exit(1);
	}
	pthread_t* hunter_thread_ids = malloc(sizeof(pthread_t) * house.hunters.count);		// Create memory allocation for an array of hunter threads
	if (!hunter_thread_ids) {
		printf("Error: memory allocation.\n");
		exit(1); 
	} 
	for (int i = 0; i < house.hunters.count; i++) {						// Create the hunter threads
		if (pthread_create(&hunter_thread_ids[i], NULL, hunter_thread, &house.hunters.data[i]) != 0) {		
			printf("Error: on thread create.\n");
			exit(1);
		}
	}
	
	pthread_join(ghost_thread_id, NULL);				// Once finished, join the ghost thread
	for (int i = 0; i < house.hunters.count; i++) {			// Once finished, join each hunter thread
		pthread_join(hunter_thread_ids[i], NULL);
	}
	
	free(hunter_thread_ids);					// Free memory allocation

	printf("\n==============================================\n");	// Banner for readability
	printf("Investigation Results\n");
	printf("==============================================\n");
	
	int hunter_success_count = 0;					// Track how many hunters left with evidence
	for (int i = 0; i < house.hunters.count; i++) {			// Print final state of each hunter
		struct Hunter hunter = house.hunters.data[i];
		const char* icon;
		if (hunter.exit_reason == LR_EVIDENCE) {
			hunter_success_count++;
			icon = "✔";
		} else {
			icon = "✘";
		}
		printf("[%s] Hunter %s (ID %d) exited because of [%s] (bored=%d fear=%d)\n", icon, hunter.name, hunter.id, exit_reason_to_string(hunter.exit_reason), hunter.boredom, hunter.fear);
	}
				
	printf("\nShared Case File Checklist:\n");			// Print summary of collected data
	const enum EvidenceType* list = NULL;
	int count = get_all_evidence_types(&list);
	for (int i = 0; i < count; i++) {
		enum EvidenceType evidence = list[i];
		const char* icon = ((house.casefile.collected & evidence) != 0) ? "✔" : "✘";
		printf("  - [%s] %s\n", icon, evidence_to_string(evidence));
	}
	
	printf("\n==============================================\n");	// Banner for readability
	printf("Victory Results\n");					// Print the outcome of the case
	printf("==============================================\n");
	printf("  - Hunters exited after identifying the ghost: %d/%d\n", hunter_success_count, house.hunters.count);
	if (house.casefile.solved) {
		printf("  - Ghost guess: %s\n", ghost_to_string((enum GhostType) house.casefile.collected));
	} else {
		printf("  - Ghost guess: Insufficient data\n");
	}
	printf("  - Actual ghost: %s\n", ghost_to_string(house.ghost.type));
	
	house_clean(&house);		// Free all memory allocation and destroy semaphores

	return 0;
}
