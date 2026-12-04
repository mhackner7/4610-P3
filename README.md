# FAT32 File System Utility


## Group Members
- **Maxwell Hackner**:
- **Kian Sweeney**:
- **Liam Tingley**:
## Division of Labor

### Part 1: Mounting the Image
- **Assigned to**: Maxwell Hackner

### Part 2: Navigation
- **Assigned to**: Maxwell Hackner

### Part 3: Create
- **Assigned to**: Liam Tingley

### Part 4: Read
- **Assigned to**: Liam Tingley

### Part 5: Update
- **Assigned to**: Kian Sweeney

### Part 6: Delete
- **Assigned to**: Kian Sweeney 

## File Listing
```
4610-P3/
├── Makefile
├── src/
│   ├── commands.c
│   ├── delete.c
│   ├── update.c
│   ├── create.c
│   ├── dir.c
│   ├── fat32.c
│   ├── main.c
│   ├── helpers.c
│   ├── lexer.c
│   └── read.c
├── include/
│   ├── commands.h
│   ├── delete.h
│   ├── update.h
│   ├── create.h
│   ├── dir.h
│   ├── fat32.h
│   ├── helpers.h
│   ├── lexer.h
│   └── read.h
└── README.md
```

# How to Compile & Execute

### Compilation
For a C/C++ example:
```bash
make
```
This will create an executable named "filesys" in a new folder "bin"

### Execution
```bash
bin/filesys fat32.img
```
This will start the program.
