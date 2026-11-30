#include <stdio.h>
#include <stdlib.h>

#include "commands.h"
#include "fat32.h"
#include "lexer.h"

int main(int argc, char *argv[]) {
	if (argc != 2) {
		fprintf(stderr, "Usage: %s <FAT32 image>\n", argv[0]);
		return EXIT_FAILURE;
	}

	shell_state state;
	if (!fat32_mount(argv[1], &state.fs))
		return EXIT_FAILURE;
	shell_init(&state);

	int done = 0;
	while (!done) {
		printf("%s%s/>", state.fs.name, state.cwd_path);
		fflush(stdout);

		char *input = get_input();
		if (input == NULL) { /* EOF (Ctrl-D) */
			printf("\n");
			break;
		}

		tokenlist *tokens = get_tokens(input);
		done = dispatch(&state, tokens);
		free_tokens(tokens);
		free(input);
	}

	fat32_unmount(&state.fs);
	return EXIT_SUCCESS;
}
