#include "ec.h"
#include "device.h"
#include "update.h"
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static volatile sig_atomic_t stopping = 0;

static void stop(int signal_number) {
    (void)signal_number;
    stopping = 1;
}

static void print_web_start(const ec_config *config, const ec_services *services) {
    if (config->web_auth == EC_WEB_BASIC)
        printf("WEB Basic Auth username: %s\n", config->web_user);
    else if (config->web_auth == EC_WEB_NONE)
        puts("WEB started without authentication.");
    else
        printf("WEB access code: %s\n", services->web_code);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        printf("Easy Connect %s (%s)\n", ec_version(), ec_family());
        return 0;
    }
    umask(0077);
    const char *root = EC_DEFAULT_ROOT;
    int argument_index = 1;
    if (argc > 2 && !strcmp(argv[1], "--root")) {
        root = argv[2];
        argument_index = 3;
    }
    if (argc <= argument_index) {
        fprintf(stderr,
                "Usage: easy-connect [--root DIRECTORY] doctor|fingerprint|serve ssh|ftp|web|both\n");
        return 2;
    }
    ec_config config;
    if (ec_config_load(&config, root)) {
        return 1;
    }
    const char *command = argv[argument_index++];
    if (!strcmp(command, "update-install") && argc == argument_index)
        return ec_update_install(&config) != 0;
    if (!strcmp(command, "update-rollback") && argc == argument_index)
        return ec_update_rollback(&config) != 0;
    if (!strcmp(command, "doctor") && argc == argument_index) {
        return ec_doctor(&config, stdout) != 0;
    }
    if (!strcmp(command, "fingerprint") && argc == argument_index) {
        return ec_fingerprint(&config) != 0;
    }
    if (!strcmp(command, "background-controller") && argc == argument_index)
        return ec_background_serve(&config);
    if (!strcmp(command, "background-status") && argc == argument_index) {
        ec_services remote;
        if (ec_background_poll(&config, &remote)) return 1;
        printf("ssh=%ld ftp=%ld owner=%ld web=%ld runtime=%s\n", (long)remote.ssh, (long)remote.ftp,
               (long)remote.controller, (long)remote.web, config.runtime);
        return 0;
    }
    if (!strcmp(command, "background-start") && argc == argument_index + 1) {
        const char *name = argv[argument_index];
        if (strcmp(name, "ssh") && strcmp(name, "ftp") && strcmp(name, "web")) return 2;
        char program[EC_PATH];
        ec_services remote;
        if (ec_path(program, sizeof program, config.root, "bin/easy-connect")) return 1;
        if (ec_background_start(&config, &remote, name, program)) return 1;
        if (!strcmp(name, "web")) print_web_start(&config, &remote);
        return 0;
    }
    if (!strcmp(command, "background-stop") && argc == argument_index + 1) {
        const char *name = argv[argument_index];
        ec_services remote;
        if (!strcmp(name, "both")) {
            if (ec_background_stop(&config, &remote, "ssh")) return 1;
            return ec_background_stop(&config, &remote, "ftp") != 0;
        }
        if (strcmp(name, "ssh") && strcmp(name, "ftp") && strcmp(name, "web")) return 2;
        return ec_background_stop(&config, &remote, name) != 0;
    }
    if (strcmp(command, "serve") || argc != argument_index + 1) return 2;
    const char *name = argv[argument_index];
    bool both = !strcmp(name, "both");
    if (!both && strcmp(name, "ssh") && strcmp(name, "ftp") && strcmp(name, "web")) return 2;
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = stop;
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);
    ec_services services;
    if (ec_services_open(&config, &services)) {
        return 1;
    }
    int result = ec_start(&config, &services, both ? "ssh" : name);
    if (!result && both) result = ec_start(&config, &services, "ftp");
    if (!result && services.web) {
        print_web_start(&config, &services);
        fflush(stdout);
    }
    while (!result && !stopping) {
        ec_poll(&services);
        if ((!strcmp(name, "ssh") && !services.ssh) || (!strcmp(name, "ftp") && !services.ftp) ||
            (!strcmp(name, "web") && !services.web) || (both && (!services.ssh || !services.ftp))) {
            result = -1;
            break;
        }
        struct timespec delay = {0, 100000000};
        nanosleep(&delay, NULL);
    }
    ec_services_close(&config, &services);
    return result != 0;
}
