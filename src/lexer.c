#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Returns NULL on EOF with no data; otherwise a heap string without the newline. */
char *get_input(void) {
	char *buffer = NULL;
	size_t bufsize = 0;
	char line[5];
	int got_any = 0;
	while (fgets(line, 5, stdin) != NULL)
	{
		got_any = 1;
		size_t addby = 0;
		char *newln = strchr(line, '\n');
		if (newln != NULL)
			addby = newln - line;
		else
			addby = strlen(line);
		buffer = (char *)realloc(buffer, bufsize + addby + 1);
		memcpy(&buffer[bufsize], line, addby);
		bufsize += addby;
		if (newln != NULL)
			break;
	}
	if (!got_any) {
		free(buffer);
		return NULL;
	}
	buffer = (char *)realloc(buffer, bufsize + 1);
	buffer[bufsize] = 0;
	return buffer;
}

tokenlist *new_tokenlist(void) {
	tokenlist *tokens = (tokenlist *)malloc(sizeof(tokenlist));
	tokens->size = 0;
	tokens->items = (char **)malloc(sizeof(char *));
	tokens->items[0] = NULL; /* make NULL terminated */
	return tokens;
}

void add_token(tokenlist *tokens, char *item) {
	size_t i = tokens->size;

	tokens->items = (char **)realloc(tokens->items, (i + 2) * sizeof(char *));
	tokens->items[i] = (char *)malloc(strlen(item) + 1);
	tokens->items[i + 1] = NULL;
	strcpy(tokens->items[i], item);

	tokens->size += 1;
}

static int is_space(char c) {
	return c == ' ' || c == '\t' || c == '\r';
}

/* Splits on whitespace. A "..." run becomes a single token with the quotes removed. */
tokenlist *get_tokens(char *input) {
	size_t len = strlen(input);
	char *buf = (char *)malloc(len + 1);
	tokenlist *tokens = new_tokenlist();
	size_t i = 0;

	while (i < len) {
		while (i < len && is_space(input[i]))
			i++;
		if (i >= len)
			break;

		size_t n = 0;
		if (input[i] == '"') {
			i++;
			while (i < len && input[i] != '"')
				buf[n++] = input[i++];
			if (i < len)
				i++; /* skip closing quote */
		} else {
			while (i < len && !is_space(input[i]))
				buf[n++] = input[i++];
		}
		buf[n] = '\0';
		add_token(tokens, buf);
	}
	free(buf);
	return tokens;
}

void free_tokens(tokenlist *tokens) {
	for (size_t i = 0; i < tokens->size; i++)
		free(tokens->items[i]);
	free(tokens->items);
	free(tokens);
}
