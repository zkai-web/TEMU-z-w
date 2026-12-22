#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <elf.h>
#include <errno.h>

/* Convert a compiled test program's .text / .data images into the two
 * $readmemh-style .coe files used by the FPGA bitstream.
 *
 * Usage: convert <inst.bin> <data.bin>
 */
int main(int argc, char* argv[])
{
	FILE *in;
	FILE *out;

	char inst_path[256];
	char data_path[256];

	int n;
	unsigned char mem[32];

	if(argc < 3) {
		fprintf(stderr, "Usage: %s <inst.bin> <data.bin>\n", argv[0]);
		return 1;
	}

	/* Never strcat into uninitialised memory: build the file names
	 * explicitly and refuse paths that would not fit. */
	if(snprintf(inst_path, sizeof(inst_path), "%s", argv[1]) >= (int)sizeof(inst_path) ||
			snprintf(data_path, sizeof(data_path), "%s", argv[2]) >= (int)sizeof(data_path)) {
		fprintf(stderr, "convert: input path too long\n");
		return 1;
	}

	in = fopen(inst_path, "rb");
	if(in == NULL) {
		fprintf(stderr, "convert: cannot open '%s'\n", inst_path);
		return 1;
	}
	out = fopen("inst_rom.coe", "w");
	if(out == NULL) {
		fprintf(stderr, "convert: cannot write 'inst_rom.coe'\n");
		fclose(in);
		return 1;
	}

	fprintf(out, "memory_initialization_radix = 16;\n");
	fprintf(out, "memory_initialization_vector =\n");
	while(!ferror(out) && fread(mem, 1, 4, in) == 4) {
		fprintf(out, "%02x%02x%02x%02x\n", mem[0], mem[1], mem[2], mem[3]);
	}
	if(ferror(in) || ferror(out)) {
		fprintf(stderr, "convert: I/O failure converting '%s' to 'inst_rom.coe': %s\n",
			inst_path, strerror(errno));
		fclose(in);
		fclose(out);
		return 1;
	}
	if(fclose(in) != 0) {
		fprintf(stderr, "convert: cannot close '%s': %s\n", inst_path, strerror(errno));
		fclose(out);
		return 1;
	}
	if(fclose(out) != 0) {
		fprintf(stderr, "convert: cannot finish 'inst_rom.coe': %s\n", strerror(errno));
		return 1;
	}

	in = fopen(data_path, "rb");
	if(in == NULL) {
		fprintf(stderr, "convert: cannot open '%s'\n", data_path);
		return 1;
	}
	out = fopen("data_ram.coe", "w");
	if(out == NULL) {
		fprintf(stderr, "convert: cannot write 'data_ram.coe'\n");
		fclose(in);
		return 1;
	}

	fprintf(out, "memory_initialization_radix = 16;\n");
	fprintf(out, "memory_initialization_vector =\n");
	while(!ferror(out) && (n = (int)fread(mem, 1, 4, in)) > 0) {
		int index;
		if(n != 4) {
			for(index = 0; index < n; index ++) {
				fprintf(out, "%02x", mem[index]);
			}
			break;
		}
		fprintf(out, "%02x%02x%02x%02x\n", mem[0], mem[1], mem[2], mem[3]);
	}
	if(ferror(in) || ferror(out)) {
		fprintf(stderr, "convert: I/O failure converting '%s' to 'data_ram.coe': %s\n",
			data_path, strerror(errno));
		fclose(in);
		fclose(out);
		return 1;
	}
	if(fclose(in) != 0) {
		fprintf(stderr, "convert: cannot close '%s': %s\n", data_path, strerror(errno));
		fclose(out);
		return 1;
	}
	if(fclose(out) != 0) {
		fprintf(stderr, "convert: cannot finish 'data_ram.coe': %s\n", strerror(errno));
		return 1;
	}

	return 0;
}
