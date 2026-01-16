#define _GNU_SOURCE

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <unistd.h>

#include "main.h"

void write_register(uint32_t addr, uint32_t val);

void send_http_response(int fd, int code, const char *title, const char *body) {
    dprintf(fd,
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: %lu\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            code, title, strlen(body), body);
}

void remove_new_dump_block(const char *path) {
    fflush(stdout);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        perror("fopen");
        return;
    }

    char *buffer = NULL;
    size_t size = 0;

    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    rewind(fp);

    buffer = malloc(size + 1);
    if (!buffer) {
        perror("malloc");
        fclose(fp);
        return;
    }

	size_t read_size = fread(buffer, 1, size, fp);
	if (read_size != size) {
	    perror("fread");
	    free(buffer);
	    fclose(fp);
	    return;
	}

	buffer[size] = '\0';
	fclose(fp);

    char *marker = strstr(buffer, "// ---- New Dump ----");
    if (marker) {
        *marker = '\0';
        printf("[REMOVE] Found added content in btset file.\n");
    } else {
        printf("[REMOVE] No marker found — no truncation needed.\n");
    }

    fp = fopen(path, "w");
    if (!fp) {
        perror("fopen (write)");
        free(buffer);
        return;
    }

    fputs(buffer, fp);
    fclose(fp);
    free(buffer);
}

int handle_reset_defaults(int client_fd, const char *method) {
    printf("[DEBUG] handle_reset_defaults() called with method: %s\n", method);
    fflush(stdout);

    if (strcmp(method, "POST") != 0) {
        send_http_response(client_fd, 405, "Method Not Allowed", "Only POST allowed");
        return -1;
    }

    FILE *fp = fopen("/lib/firmware/topst_isp_fw_ai_imx219.btset", "r");
    if (!fp) {
        send_http_response(client_fd, 500, "Internal Server Error", "Dump file not found");
        return -1;
    }

    uint32_t addr, val;
    while (fscanf(fp, "%x %x", &addr, &val) == 2) {
        write_register(addr, val);
    }
    fclose(fp);

    remove_new_dump_block("/lib/firmware/topst_isp_fw_ai_imx219.btset");

    send_http_response(client_fd, 200, "OK", "Defaults applied");
    return 0;
}

