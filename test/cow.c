// SPDX-License-Identifier: GPL-2.0+
/*
 * Simple program to create a 2MB anonymous area shared by parent and
 * child process for CoW (copy-on-write) scenario.
 *
 * Author: Gavin Shan <shan.gavin@gmail.com> 2026
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>

int main(void)
{
	pid_t pid;
	int pipefd[2];
	void *buf;
	char key;

	/* Allocate a 2MB anonymous region and prohibit THP on it. */
	buf = mmap(NULL, 0x200000, PROT_READ | PROT_WRITE,
		    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (buf == MAP_FAILED) {
		perror("mmap");
		exit(EXIT_FAILURE);
	}

	if (madvise(buf, 0x200000, MADV_NOHUGEPAGE) == -1) {
		perror("madvise(MADV_NOHUGEPAGE)");
		exit(EXIT_FAILURE);
	}

	printf("Press any key to pgfault...\n");
        scanf("%c", &key);
	memset(buf, 0, 0x1000);

	if (pipe(pipefd) == -1) {
		perror("pipe");
		exit(EXIT_FAILURE);
	}

	pid = fork();
	if (pid == -1) {
		perror("fork");
		exit(EXIT_FAILURE);
	}

	if (pid == 0) {
		ssize_t n;
		char rmsg[32];

		/* Child: read from the pipe */
		close(pipefd[1]);
		n = read(pipefd[0], rmsg, sizeof(rmsg) - 1);
		if (n > 0) {
			rmsg[n] = '\0';
			printf("child  (pid %d): received <%s>\n", getpid(), rmsg);
		}

		/* Cow on the first page */
		memset(buf, 0, 0x1000);

		/* Wait for instructions to exit */
		n = read(pipefd[0], rmsg, sizeof(rmsg) - 1);
		if (n > 0) {
			rmsg[n] = '\0';
			printf("child  (pid %d): received <%s>\n", getpid(), rmsg);
		}

		close(pipefd[0]);
		_exit(EXIT_SUCCESS);
	} else {
		const char *smsg0 = "do_memset";
		const char *smsg1 = "do_exit";

		/* Parent: writes to the pipe */
                close(pipefd[0]);

		printf("Press any key for child to COW...\n");
		scanf("%c", &key);
		write(pipefd[1], smsg0, strlen(smsg0));

		printf("Press any key for child to exit...\n");
		scanf("%c", &key);
		write(pipefd[1], smsg1, strlen(smsg1));

		close(pipefd[1]);
		wait(NULL);

		printf("Press any key for parent to COW...\n");
		scanf("%c", &key);
		memset(buf, 0, 0x1000);

		printf("Press any key for parent to exit...\n");
		scanf("%c", &key);
	}

	munmap(buf, 0x200000);
	return 0;
}
