# Final Project, Ghost Hunting Simulation

This program runs a multi-threaded simulation of a ghost hunt. Developed on the Oracle VirtualBox VM in a Linux environment (ubuntu 24.04).

## Building and Running
1. Open the terminal and navigate to the folder containing the program's files.
2. Type the command "make"
3. If no error message appears, then compilation has been successfully completed.
4. From this directory, type the command "./final" to execute the project.
5. Enter the name and ID of a hunter.
6. This input processs will loop until the exit condition has been met.
7. Actions are then logged, and a simulation summary will be produced.

## File Purpose 
	defs.h		Defines all structures and function headers.
	house.c		Implements defs.h, specifically functions dedicated to manipulating the house structure and its sub-structures.
	hunter.c	Implements defs.h, specifically functions dedicated to manipulating the hunter structure and its sub-structures.
	ghost.c		Implements defs.h, specifically functions dedicated to manipulating the ghost structure.
	helpers.h	Defines some helper functions
	helpers.c	Implements all of helpers.c
	main.c		Handles main control flow and terminal output

## Bonus Items
	1) Detailed documentation
	
## Sources
	- Course lecture slides 
	- Course notes chapters 1 to 5
	
## Credits
	- Developed individually by Nicholas Ebner (101362020)
