// Sample from a separate process so the measurement itself doesn't wake Coroner.
#include <mach/mach_time.h>
#include <libproc.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int sample(pid_t pid, struct rusage_info_v2 *usage) {
    return proc_pid_rusage(pid, RUSAGE_INFO_V2, (rusage_info_t *)usage);
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    pid_t pid;
    if (posix_spawn(&pid, argv[1], NULL, NULL, argv + 1, environ)) {
        fprintf(stderr, "Cannot start %s\n", argv[1]);
        return 1;
    }
    struct rusage_info_v2 start, end;
    mach_timebase_info_data_t timebase;
    mach_timebase_info(&timebase);
    double msPerTick = (double)timebase.numer / timebase.denom / 1e6;
    int result = 1;
    sleep(2);
    if (sample(pid, &start) || !start.ri_resident_size) goto cleanup;
    sleep(10);
    if (sample(pid, &end) || !end.ri_resident_size) goto cleanup;
    printf("Physical footprint: %.2f MiB, RSS: %.2f MiB\n",
           end.ri_phys_footprint / 1048576., end.ri_resident_size / 1048576.);
    printf("10 s idle: %.3f ms CPU (user + system), %llu idle wakeups\n",
           (end.ri_user_time - start.ri_user_time + end.ri_system_time - start.ri_system_time) * msPerTick,
           (unsigned long long)(end.ri_pkg_idle_wkups - start.ri_pkg_idle_wkups));
    result = 0;
cleanup:
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
    if (result) fprintf(stderr, "Unable to sample Coroner\n");
    return result;
}
