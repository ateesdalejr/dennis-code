#include <stdio.h>  /* To print output to the screen */
#include <fcntl.h>  /* Needed for open */
#include <dirent.h> /* Listing and navigating directories  */
#include <unistd.h> /* Needed to get working directory.    */
#include <limits.h> /* Limits library needed for maximums. */
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>

#define MAX_RESPONSE_SIZE 1024*100

struct MemoryStruct
{
	char *memory; /* The memory of responses. */
	size_t size; /* Total size of allocated memory, not including the null terminator. */
};

/* Write callback function, technically stolen from libcurl, but is a bit safer. 
 * Copies contents into user provided memory object, reallocs, fails if exceeds
 * size or memory constraints. Null terminates. */
size_t write_cb(char *contents, size_t member_size, size_t member_count, void *p_user)
{
	size_t real_size = member_size * member_count;
	struct MemoryStruct *p_memory = (struct MemoryStruct *)p_user;
	
	if (real_size > MAX_RESPONSE_SIZE - p_memory->size)
	{
		fprintf(stderr, "Failed to allocate memory: response too large.");
		return 1;
	}

	if ((p_memory->memory = realloc(p_memory->memory, p_memory->size + real_size + 1)) == NULL)
	{
		fprintf(stderr, "Failed to realloc memory: probably out.");
		return 1;
	}

	if (!memcpy(&p_memory->memory[p_memory->size], contents, real_size))
	{
		fprintf(stderr, "Failed to memcpy: idk what's wrong bro.");
		return 1;
	}

	p_memory->size += real_size;
	p_memory->memory[p_memory->size] = '\0';

	return real_size;
}

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		fprintf(stderr, "dennis requires at minimum 1 arg. ex. dennis [stringy boi]\n");
		return 1;
	}

	printf("\nHello World from Dennis!");
	for (; argc > 0; argc--)
	{
		printf("\n%s", argv[argc-1]);
	}

	static const char *payload = "{\"model\": \"tinyllama\",\"prompt\": \"Why is the sky blue?\",\"stream\": false}";
	struct MemoryStruct mem;
	if (!(mem.memory = (char *)malloc(1)))
	{
		fprintf(stderr, "Failed to allocate initial empty buffer for response data.");
		return 1;
	}
	*(mem.memory) = '\0';
	mem.size = 0;


	CURL *curl = curl_easy_init();
	if (curl == NULL) {
		fprintf(stderr, "You broke it.");
		return 1; /* There was a sad error and curl didn't work. */
	}

	/* We assume curl didn't do something silly at this point and exists */
	CURLcode result;
	struct curl_slist *header_list = NULL;
	header_list = curl_slist_append(header_list, "Content-Type: application/json");
	header_list = curl_slist_append(header_list, "Accept: application/json");

	curl_easy_setopt(curl, CURLOPT_URL, "https://mlvoca.com/api/generate");


	/* send all data to this function */
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
 
 	/* we pass our 'chunk' struct to the callback function */
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&mem);


	/* Let them know, we are going to be sending JSON. */
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
	/* This is going to be a POST */
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	/* give 'em the payload */
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);


	result = curl_easy_perform(curl);


	printf("%s", mem.memory);


	/* Cleanup our mess */

	curl_slist_free_all(header_list);
	curl_easy_cleanup(curl);
	free(mem.memory);
}
