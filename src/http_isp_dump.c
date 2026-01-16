#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>

#include "main.h"

int handle_save_isp_dump(FILE *client_stream, FILE *client_body, int content_length, const char *raw_header, int bytes_read) {
    if (content_length <= 0) {
        fprintf(client_stream, "HTTP/1.1 411 Length Required\r\n"
                               "Content-Type: text/plain\r\n"
                               "Connection: close\r\n\r\n"
                               "Content-Length header missing or invalid");
        return -1;
    }

    const char *header_end = strstr(raw_header, "\r\n\r\n");
    if (!header_end) {
        fprintf(client_stream, "HTTP/1.1 400 Bad Request\r\n"
                               "Content-Type: text/plain\r\n"
                               "Connection: close\r\n\r\n"
                               "Malformed HTTP header");
        return -1;
    }

    header_end += 4;
    int header_length = header_end - raw_header;
    int body_in_buffer_len = bytes_read - header_length;

    char *buffer = malloc(content_length + 1);
    if (!buffer) {
        fprintf(client_stream, "HTTP/1.1 500 Internal Server Error\r\n"
                               "Content-Type: text/plain\r\n"
                               "Connection: close\r\n\r\n"
                               "Memory allocation failed");
        return -1;
    }

    memcpy(buffer, header_end, body_in_buffer_len);
    int client_fd = fileno(client_body);
    ssize_t total = body_in_buffer_len;
    while (total < content_length) {
        ssize_t n = read(client_fd, buffer + total, content_length - total);
        if (n <= 0) {
            free(buffer);
            fprintf(client_stream, "HTTP/1.1 500 Internal Server Error\r\n"
                                   "Content-Type: text/plain\r\n"
                                   "Connection: close\r\n\r\n"
                                   "Failed to read body");
            return -1;
        }
        total += n;
    }
    buffer[content_length] = '\0';

    const char *file_path = "/lib/firmware/topst_isp_fw_d3_imx219.btset";
    const char *MARKER = "// ---- New Dump ----\n";
    FILE *f = fopen(file_path, "r");
    char *head = NULL, *tail = NULL;

	if (f) {
	    fseek(f, 0, SEEK_END);
		long len = ftell(f);
	    rewind(f);
	    char *file_content = malloc(len + 1);
	    if (!file_content) {
	        fclose(f);
	        free(buffer);
	        fprintf(client_stream, "HTTP/1.1 500 Internal Server Error\r\n"
	                               "Content-Type: text/plain\r\n"
	                               "Connection: close\r\n\r\n"
	                               "Memory allocation failed (file_content)");
	        return -1;
	    }

	    size_t read_len = fread(file_content, 1, len, f);
	    if (read_len != len) {
	        fclose(f);
	        free(file_content);
	        free(buffer);
	        fprintf(client_stream, "HTTP/1.1 500 Internal Server Error\r\n"
	                               "Content-Type: text/plain\r\n"
	                               "Connection: close\r\n\r\n"
	                               "Failed to read file completely");
	        return -1;
	    }

	    file_content[len] = '\0';
	    fclose(f);

        char *marker_pos = strstr(file_content, MARKER);
        if (marker_pos) {
            *marker_pos = '\0';
            head = strdup(file_content);
            tail = strdup(marker_pos + strlen(MARKER));
        } else {
            head = strdup(file_content);
            tail = strdup("");
        }
        free(file_content);
    } else {
        head = strdup("");
        tail = strdup("");
    }

    typedef struct {
        char btp[16];
        char bta[16];
        char btw[32];
    } Block;

    Block new_blocks[1024];
    int new_count = 0;

    char *line = strtok(buffer, "\n");
    while (line) {
        unsigned int addr, val;
        if (sscanf(line, "0x%x 0x%x", &addr, &val) == 2) {
            unsigned int trimmed_addr = addr & 0xFFF;
            unsigned int btp_nibble = (addr >> 12) & 0xF;

			if (trimmed_addr == 0x030) {
				line = strtok(NULL, "\n");
	            continue;
			}

            snprintf(new_blocks[new_count].btp, sizeof(new_blocks[new_count].btp), "btp0x000%x", btp_nibble);
            snprintf(new_blocks[new_count].bta, sizeof(new_blocks[new_count].bta), "bta0x0%03x", trimmed_addr);
            snprintf(new_blocks[new_count].btw, sizeof(new_blocks[new_count].btw), "btw0x%08x", val);
            new_count++;
        }
        line = strtok(NULL, "\n");
    }

    char *filtered_tail = strdup(tail);
	char *p = strstr(filtered_tail, "btp0x0000\nbta0x0030\nbtw0xFFFFFFFF\n");
	while (p) {
	    memmove(p, p + strlen("btp0x0000\nbta0x0030\nbtw0xFFFFFFFF\n"),
	            strlen(p + strlen("btp0x0000\nbta0x0030\nbtw0xFFFFFFFF\n")) + 1);
	    p = strstr(filtered_tail, "btp0x0000\nbta0x0030\nbtw0xFFFFFFFF\n");
	}

    for (int i = 0; i < new_count; ++i) {
        char *p1 = strstr(filtered_tail, new_blocks[i].btp);
        while (p1) {
            char *p2 = strstr(p1, new_blocks[i].bta);
            if (p2 && p2 - p1 < 64) {
                char *blk_start = p1;
				char *btp_end = strchr(p1, '\n');
				if (!btp_end) break;

				char *bta_end = strchr(btp_end + 1, '\n');
				if (!bta_end) break;

				char *btw_end = strchr(bta_end + 1, '\n');
				if (!btw_end) break;

				memmove(blk_start, btw_end + 1, strlen(btw_end + 1) + 1);
				break;
            }
            p1 = strstr(p1 + 1, new_blocks[i].btp);
        }
    }

    f = fopen(file_path, "w");
	if (f) {
		size_t head_len = strlen(head);
		while (head_len > 0 && head[head_len - 1] == '\n') {
		    head[--head_len] = '\0';
		}
		if (head_len > 0)
		    fprintf(f, "%s\n%s", head, MARKER);
		else
		    fprintf(f, "%s", MARKER);

        if (strlen(filtered_tail) > 0)
            fprintf(f, "%s", filtered_tail);

        for (int i = 0; i < new_count; ++i) {
            fprintf(f, "%s\n%s\n%s\n", new_blocks[i].btp, new_blocks[i].bta, new_blocks[i].btw);
        }
		fprintf(f, "btp0x0000\nbta0x0030\nbtw0xFFFFFFFF\n");
        fclose(f);
    }

    free(head);
    free(tail);
    free(filtered_tail);
    free(buffer);

    const char *response_body = "{\"status\": \"ok\", \"message\": \"Saved ISP settings\"}";
    fprintf(client_stream,
            "HTTP/1.1 200 OK\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Content-Type: application/json\r\n"
            "Connection: close\r\n"
            "Content-Length: %lu\r\n\r\n"
            "%s",
            strlen(response_body),
            response_body);
    fflush(client_stream);

    return 0;
}

