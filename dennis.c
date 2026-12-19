#include <stdio.h>  /* To print output to the screen */
#include <fcntl.h>  /* Needed for open */
#include <dirent.h> /* Listing and navigating directories  */
#include <unistd.h> /* Needed to get working directory.    */
#include <limits.h> /* Limits library needed for maximums. */
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "cJSON/cJSON.h"

#define LLM_API_URL "http://localhost:11434/api/generate"
#define LLM_MODEL "lfm3:latest"
#define LLM_SYSTEM_PROMPT "You are Dennis, a helpful AI assistant who is nammed after Dennis Ritchie the creator of C."
#define MAX_RESPONSE_SIZE 1024*100

struct MemoryStruct
{
	char *memory; /* The memory of responses. */
	size_t size; /* Total size of allocated memory, not including the null terminator. */
};

struct llm {
	CURL *curl;
	struct MemoryStruct mem;
};

/* Write callback function, technically stolen from libcurl, but is a bit safer. 
 * Copies contents into user provided memory object, reallocs, fails if exceeds
 * size or memory constraints. Null terminates. */
size_t write_cb(char *contents, size_t member_size, size_t member_count, void *p_user);

int llm_get_completion(struct llm *llm, char *prompt);

struct llm *llm_init();

int llm_cleanup(struct llm *p_llm);

int main(int argc, char *argv[])
{
	/* Initialize the LLM data structs */
	struct llm *llm = llm_init();
/* Basically.
 * 	char *completion = malloc(MAX_COMPLETION_SIZE);
 * 	if (!call_llm(systemprompt + userprompt, &completion))
 * 		return 1; bad stuff
 * 	parse_tool_calls(completion);
 *
 *
 *
 *
 * 	int parse_tool_calls(char *completion)
 * 	{
 * 		for char in completion
 * 			if char is beginning of tool call
 * 				parse_tool_call(completion);
 * 			else:
 * 				next_chars
 * 	}
 *
 * */

	char prompt[256];
	
	char cwd[PATH_MAX];

	if (getcwd(cwd, sizeof(cwd)) != NULL) {
		printf("Current working directory: %s\n", cwd);
	} else {
		perror("getcwd() error");
		return 1;
	}

	while (1)
	{
		prompt[0] = '\0';
		printf("\n> ");
		fgets(prompt, sizeof(prompt)-1, stdin);
		if (!strcmp(prompt, "/exit")) break;
		
		llm_get_completion(llm, prompt);
	}


	/* Cleanup our mess */
	llm_cleanup(llm);
}

/* Gets a completion for the given prompt. */
int llm_get_completion(struct llm *llm, char *prompt)
{
	if (!(llm->mem.memory = (char *)malloc(1)))
	{
		fprintf(stderr, "Failed to allocate initial empty buffer for response data.");
		exit(1);
	}
	*(llm->mem.memory) = '\0';
	llm->mem.size = 0;


	/*printf("We're in get_completion now\n");*/
	/* We assume curl didn't do something silly at this point and exists */
	CURLcode result;
	struct curl_slist *header_list = NULL;
	header_list = curl_slist_append(header_list, "Content-Type: application/json");
	header_list = curl_slist_append(header_list, "Accept: application/json");

	curl_easy_setopt(llm->curl, CURLOPT_URL, LLM_API_URL);


	/* send all data to this function */
	curl_easy_setopt(llm->curl, CURLOPT_WRITEFUNCTION, write_cb);
 
 	/* we pass our 'chunk' struct to the callback function */
	curl_easy_setopt(llm->curl, CURLOPT_WRITEDATA, (void *)&(llm->mem));


	/* Let them know, we are going to be sending JSON. */
	curl_easy_setopt(llm->curl, CURLOPT_HTTPHEADER, header_list);
	/* This is going to be a POST */
	curl_easy_setopt(llm->curl, CURLOPT_POST, 1L);

	cJSON *req = cJSON_Parse("{\"model\": \"" LLM_MODEL "\", \"think\":\"high\",\"system\": \"" LLM_SYSTEM_PROMPT "\",\"prompt\": \"Is your name dennis?\",\"stream\": false}");
	cJSON *req_prompt = cJSON_GetObjectItemCaseSensitive(req, "prompt");
	cJSON_SetValuestring(req_prompt, prompt);

	/* give 'em the payload */
	/*printf("\n%s\n", cJSON_Print(req));*/

	curl_easy_setopt(llm->curl, CURLOPT_POSTFIELDS, cJSON_Print(req));
	result = curl_easy_perform(llm->curl);


	if (result != CURLE_OK)
	{
		fprintf(stderr, "Failed to get good response to post: %s\n", curl_easy_strerror(result));
		return 1;
	}


	/*printf("%s\n\n", llm->mem.memory);*/
	cJSON *json = cJSON_Parse(llm->mem.memory);
	cJSON *response = cJSON_GetObjectItemCaseSensitive(json, "response");
	printf("%s\n", response->valuestring);
	
	cJSON_Delete(json);
	cJSON_Delete(req);

	curl_slist_free_all(header_list);

	free(llm->mem.memory);
	return 0;
}

struct llm *llm_init()
{
	struct llm *p_temp_llm;
	if ((p_temp_llm = malloc(sizeof(struct llm))) == NULL)
	{
		fprintf(stderr, "failed to allocate memory for LLM struct");
		exit(1);
	}

	/* Init curl, so the rest of the time we are happy. */
	p_temp_llm->curl = curl_easy_init();
	if (p_temp_llm->curl == NULL) {
		fprintf(stderr, "You broke it.");
		exit(1); /* There was a sad error and curl didn't work. */
	}

	return p_temp_llm;
}

int llm_cleanup(struct llm *p_llm)
{
	curl_easy_cleanup(p_llm->curl);
	return 0;
}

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
		exit(1);
	}

	if ((p_memory->memory = realloc(p_memory->memory, p_memory->size + real_size + 1)) == NULL)
	{
		fprintf(stderr, "Failed to realloc memory: probably out.");
		exit(1);
	}

	if (!memcpy(&p_memory->memory[p_memory->size], contents, real_size))
	{
		fprintf(stderr, "Failed to memcpy: idk what's wrong bro.");
		exit(1);
	}

	p_memory->size += real_size;
	p_memory->memory[p_memory->size] = '\0';

	return real_size;
}
