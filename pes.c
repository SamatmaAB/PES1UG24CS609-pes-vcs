// pes.c — CLI entry point and command dispatch
//
// This file is PROVIDED. Do not modify.

#include "pes.h"
#include "index.h"
#include "commit.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// ─── PROVIDED: Command Implementations ──────────────────────────────────────

// Usage: pes init
void cmd_init(void) {
    if (mkdir(PES_DIR, 0755) != 0 && access(PES_DIR, F_OK) != 0) {
        fprintf(stderr, "error: failed to create %s\n", PES_DIR);
        return;
    }
    mkdir(OBJECTS_DIR, 0755);
    mkdir(".pes/refs", 0755);
    mkdir(REFS_DIR, 0755);

    if (access(HEAD_FILE, F_OK) != 0) {
        FILE *f = fopen(HEAD_FILE, "w");
        if (f) {
            fprintf(f, "ref: refs/heads/main\n");
            fclose(f);
        }
    }

    printf("Initialized empty PES repository in %s/\n", PES_DIR);
}

// Usage: pes add <file>...
void cmd_add(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: pes add <file>...\n");
        return;
    }

    Index index;
    if (index_load(&index) != 0) {
        fprintf(stderr, "error: failed to load index\n");
        return;
    }

    for (int i = 2; i < argc; i++) {
        if (index_add(&index, argv[i]) != 0) {
            fprintf(stderr, "error: failed to add '%s'\n", argv[i]);
        }
    }
}

// Usage: pes status
void cmd_status(void) {
    Index index;
    if (index_load(&index) != 0) {
        fprintf(stderr, "error: failed to load index\n");
        return;
    }

    printf("Changes to be committed:\n");
    for (int i = 0; i < index.count; i++) {
        const IndexEntry *entry = &index.entries[i];
        printf("    %s\n", entry->path);
    }
}

// Usage: pes commit -m <message>
void cmd_commit(int argc, char *argv[]) {
    if (argc < 4 || strcmp(argv[2], "-m") != 0) {
        fprintf(stderr, "Usage: pes commit -m <message>\n");
        return;
    }

    const char *message = argv[3];

    // Load the index
    Index index;
    if (index_load(&index) != 0) {
        fprintf(stderr, "error: failed to load index\n");
        return;
    }

    // Create a tree object from the index
    ObjectID tree_id;
    if (tree_from_index(&tree_id) != 0) {
        fprintf(stderr, "error: failed to write tree object\n");
        return;
    }

    // Read the current HEAD commit (if any)
    ObjectID parent_id;
    int has_parent = (head_read(&parent_id) == 0);

    // Create a new commit object
    ObjectID commit_id;
    if (commit_create(&tree_id, has_parent ? &parent_id : NULL, "Author", "Committer", message, &commit_id) != 0) {
        fprintf(stderr, "error: failed to create commit\n");
        return;
    }

    // Update HEAD to point to the new commit
    if (head_update(&commit_id) != 0) {
        fprintf(stderr, "error: failed to update HEAD\n");
        return;
    }

    printf("[main] %s\n\n    %s\n", hash_to_hex(&commit_id), message);
}

// Callback for commit_walk used by cmd_log.
static void print_commit(const ObjectID *id, const Commit *commit, void *ctx) {
    (void)ctx;
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id, hex);
    printf("commit %s\n", hex);
    printf("Author: %s\n", commit->author);
    printf("Date:   %llu\n", (unsigned long long)commit->timestamp);
    printf("\n    %s\n\n", commit->message);
}

// Usage: pes log
void cmd_log(void) {
    ObjectID head_id;
    if (head_read(&head_id) != 0) {
        fprintf(stderr, "error: no commits yet\n");
        return;
    }

    // Traverse the commit history
    int callback(const Commit *commit) {
        printf("commit %s\n", hash_to_hex(&commit->id));
        if (commit->has_parent) {
            printf("Parent: %s\n", hash_to_hex(&commit->parent));
        }
        printf("Author: %s\n", commit->author);
        printf("Date: %ld\n", commit->timestamp);
        printf("\n    %s\n\n", commit->message);
        return 0; // Continue traversal
    }

    if (commit_walk(&head_id, callback) != 0) {
        fprintf(stderr, "error: failed to traverse commit history\n");
    }
}

// Usage: pes branch
void cmd_branch(void) {
    printf("* main\n");
}

// Usage: pes help
void cmd_help(void) {
    printf("PES Commands:\n");
    printf("  init       Initialize a new repository\n");
    printf("  add        Add files to the staging area\n");
    printf("  commit     Commit changes\n");
    printf("  status     Show the status of the repository\n");
    printf("  log        Show the commit history\n");
    printf("  branch     List branches\n");
}

// ─── PROVIDED: Command dispatch ─────────────────────────────────────────────

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: pes <command> [args]\n");
        fprintf(stderr, "\nCommands:\n");
        fprintf(stderr, "  init            Create a new PES repository\n");
        fprintf(stderr, "  add <file>...   Stage files for commit\n");
        fprintf(stderr, "  status          Show working directory status\n");
        fprintf(stderr, "  commit -m <msg> Create a commit from staged files\n");
        fprintf(stderr, "  log             Show commit history\n");
        return 1;
    }

    const char *cmd = argv[1];

    if      (strcmp(cmd, "init") == 0)     cmd_init();
    else if (strcmp(cmd, "add") == 0)      cmd_add(argc, argv);
    else if (strcmp(cmd, "status") == 0)   cmd_status();
    else if (strcmp(cmd, "commit") == 0)   cmd_commit(argc, argv);
    else if (strcmp(cmd, "log") == 0)      cmd_log();
    else if (strcmp(cmd, "branch") == 0)   cmd_branch();
    else if (strcmp(cmd, "help") == 0)     cmd_help();
    else {
        fprintf(stderr, "Unknown command: %s\n", cmd);
        fprintf(stderr, "Run 'pes' with no arguments for usage.\n");
        return 1;
    }

    return 0;
}
