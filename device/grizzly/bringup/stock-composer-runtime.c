// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define ROOT "/grizzly-composer-root"
#define TIMER "/grizzly-composer/.timer-armed"

/* The arm64 userspace ABI for the stock binderfs control device. */
struct binderfs_device {
	char name[256];
	unsigned int major;
	unsigned int minor;
};

#define BINDER_CTL_ADD _IOWR('b', 1, struct binderfs_device)

static int timed_return(void)
{
	static const char message[] = "<6>grizzly-composer: timed warm return requested deadline_s=90\n";
	const struct timespec deadline = { .tv_sec = 90 };
	struct timespec now;
	int log, marker, wait_status;

	if (setsid() < 0 || signal(SIGTERM, SIG_IGN) == SIG_ERR ||
	    clock_gettime(CLOCK_BOOTTIME, &now) < 0 || now.tv_sec >= deadline.tv_sec)
		return 1;
	log = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
	if (log < 0)
		return 1;
	marker = open(TIMER, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (marker < 0)
		return 1;
	close(marker);

	do {
		wait_status = clock_nanosleep(CLOCK_BOOTTIME, TIMER_ABSTIME, &deadline, NULL);
	} while (wait_status == EINTR);
	if (wait_status)
		return 1;

	(void)write(log, message, sizeof(message) - 1);
	return reboot(RB_AUTOBOOT) < 0;
}

static int add_binders(void)
{
	static const char *const names[] = { "binder", "hwbinder", "vndbinder" };
	int control = open(ROOT "/dev/binderfs/binder-control", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
	struct binderfs_device device;
	struct stat st;
	char path[sizeof(ROOT) + 48], target[48];
	unsigned int i;

	if (control < 0)
		return 1;
	for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		snprintf(path, sizeof(path), ROOT "/dev/binderfs/%s", names[i]);
		if (lstat(path, &st) < 0) {
			if (errno != ENOENT)
				return 1;
			memset(&device, 0, sizeof(device));
			snprintf(device.name, sizeof(device.name), "%s", names[i]);
			if (ioctl(control, BINDER_CTL_ADD, &device) < 0 || lstat(path, &st) < 0)
				return 1;
		}
		if (!S_ISCHR(st.st_mode) || chmod(path, 0666) < 0)
			return 1;
		snprintf(path, sizeof(path), ROOT "/dev/%s", names[i]);
		snprintf(target, sizeof(target), "/dev/binderfs/%s", names[i]);
		if (symlink(target, path) < 0)
			return 1;
	}
	return close(control) < 0;
}

static int boot_android(void)
{
	int log;
	char *const argv[] = { "/system/bin/init", "selinux_setup", NULL };
	char *const env[] = {
		"PATH=/system/bin:/vendor/bin",
		"ANDROID_ROOT=/system",
		"ANDROID_DATA=/data",
		"ANDROID_RUNTIME_ROOT=/apex/com.android.runtime",
		"INIT_FORCE_NORMAL_BOOT=1",
		"INIT_STARTED_AT=0",
		NULL,
	};

	if (getpid() != 1)
		return 1;
	log = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
	/* The stock linker runs before init installs kernel logging. Preserve its
	 * diagnostic on a failed load instead of losing it with the old console. */
	if (log >= 0 && dup2(log, STDERR_FILENO) == STDERR_FILENO &&
	    fcntl(STDERR_FILENO, F_SETFD, 0) == 0 &&
	    chroot(ROOT) == 0 && chdir("/") == 0)
		execve(argv[0], argv, env);
	if (log >= 0)
		(void)dprintf(log, "<3>grizzly-composer: restricted init exec failed errno=%d\n", errno);
	/* PID 1 must not exit if the final exec unexpectedly fails. */
	for (;;)
		pause();
}

int main(int argc, char **argv)
{
	if (argc != 2)
		return 2;
	if (!strcmp(argv[1], "return"))
		return timed_return();
	if (!strcmp(argv[1], "binder"))
		return add_binders();
	if (!strcmp(argv[1], "android"))
		return boot_android();
	return 2;
}
