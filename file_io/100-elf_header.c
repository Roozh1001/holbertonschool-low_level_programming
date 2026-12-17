#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>

#define CLASS_IDX 4
#define DATA_IDX 5
#define VERSION_IDX 6
#define OSABI_IDX 7
#define ABIVER_IDX 8

/**
 * exit_err - prints an error message to stderr and exits with 98
 * @msg: error message
 * @name: file name to append (can be NULL)
 */
void exit_err(const char *msg, const char *name)
{
	if (name)
		dprintf(STDERR_FILENO, "%s %s\n", msg, name);
	else
		dprintf(STDERR_FILENO, "%s\n", msg);
	exit(98);
}

/**
 * print_start - prints Magic, Class, Data and Version
 * @h: ELF header buffer
 */
void print_start(unsigned char *h)
{
	int i;

	printf("ELF Header:\n  Magic:   ");
	for (i = 0; i < 16; i++)
		printf("%02x%c", h[i], i == 15 ? '\n' : ' ');
	printf("  Class:                             ");
	if (h[CLASS_IDX] == 1)
		printf("ELF32\n");
	else if (h[CLASS_IDX] == 2)
		printf("ELF64\n");
	else
		printf("<unknown: %x>\n", h[CLASS_IDX]);
	printf("  Data:                              ");
	if (h[DATA_IDX] == 1)
		printf("2's complement, little endian\n");
	else if (h[DATA_IDX] == 2)
		printf("2's complement, big endian\n");
	else
		printf("<unknown: %x>\n", h[DATA_IDX]);
	printf("  Version:                           %d", h[VERSION_IDX]);
	if (h[VERSION_IDX] == 1)
		printf(" (current)");
	printf("\n");
}

/**
 * print_osabi - prints the OS/ABI and ABI Version fields
 * @h: ELF header buffer
 */
void print_osabi(unsigned char *h)
{
	static const char * const names[] = {
		"UNIX - System V", "UNIX - HP-UX", "UNIX - NetBSD",
		"UNIX - GNU", NULL, NULL, "UNIX - Solaris", "UNIX - AIX",
		"UNIX - IRIX", "UNIX - FreeBSD", "UNIX - Tru64", NULL,
		"UNIX - OpenBSD"
	};
	unsigned char os = h[OSABI_IDX];

	printf("  OS/ABI:                            ");
	if (os < 13 && names[os])
		printf("%s\n", names[os]);
	else if (os == 97)
		printf("ARM\n");
	else if (os == 255)
		printf("Standalone App\n");
	else
		printf("<unknown: %x>\n", os);
	printf("  ABI Version:                       %d\n", h[ABIVER_IDX]);
}

/**
 * print_type_entry - prints the Type and Entry point address fields
 * @h: ELF header buffer
 */
void print_type_entry(unsigned char *h)
{
	static const char * const types[] = {
		"NONE (None)", "REL (Relocatable file)",
		"EXEC (Executable file)", "DYN (Shared object file)",
		"CORE (Core file)"
	};
	unsigned int type;
	uint64_t entry = 0;
	int i, size;

	if (h[DATA_IDX] == 2)
		type = (h[16] << 8) | h[17];
	else
		type = (h[17] << 8) | h[16];
	printf("  Type:                              ");
	if (type < 5)
		printf("%s\n", types[type]);
	else
		printf("<unknown>: %x\n", type);
	size = (h[CLASS_IDX] == 1) ? 4 : 8;
	for (i = 0; i < size; i++)
	{
		if (h[DATA_IDX] == 2)
			entry = (entry << 8) | h[24 + i];
		else
			entry |= (uint64_t)h[24 + i] << (i * 8);
	}
	printf("  Entry point address:               0x%lx\n",
	       (unsigned long)entry);
}

/**
 * main - displays the information contained in the ELF header
 * @argc: argument count
 * @argv: argument vector
 *
 * Return: 0 on success
 */
int main(int argc, char *argv[])
{
	unsigned char h[64];
	int fd;
	ssize_t r;

	if (argc != 2)
		exit_err("Usage: elf_header elf_filename", NULL);
	fd = open(argv[1], O_RDONLY);
	if (fd == -1)
		exit_err("Error: Can't read from file", argv[1]);
	r = read(fd, h, 64);
	if (r == -1)
		exit_err("Error: Can't read from file", argv[1]);
	if (r < 52 || h[0] != 0x7f || h[1] != 'E' ||
	    h[2] != 'L' || h[3] != 'F')
		exit_err("Error: Not an ELF file -", argv[1]);
	print_start(h);
	print_osabi(h);
	print_type_entry(h);
	if (close(fd) == -1)
	{
		dprintf(STDERR_FILENO, "Error: Can't close fd %d\n", fd);
		exit(98);
	}
	return (0);
}
