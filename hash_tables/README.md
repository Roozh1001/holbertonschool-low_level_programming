# C - Hash tables

This project is part of the Holberton School low-level programming curriculum.
It implements a hash table in C, using chaining to handle collisions.

## Requirements

- Compiled on Ubuntu 20.04 LTS with `gcc -Wall -Werror -Wextra -pedantic -std=gnu89`
- Code follows the Betty style
- No global variables
- No more than 5 functions per file

## Files

| File | Description |
|------|-------------|
| `hash_tables.h` | Header file with the data structures and function prototypes |
| `0-hash_table_create.c` | Function that creates a hash table |

## Data structures

- `hash_node_t`: a node of the hash table (key, value, next)
- `hash_table_t`: the hash table (size, array of node pointers)

## Author

Roozh1001
