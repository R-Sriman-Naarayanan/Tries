#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_KEY_BITS 100
#define INPUT_BUF_SIZE 102

/* Each node represents one point in a path of bits from the root. */
typedef struct BinaryTrieNode {
    bool is_end;                 /* True when this path is a complete key. */
    struct BinaryTrieNode *left; /* Bit 0 */
    struct BinaryTrieNode *right; /* Bit 1 */
} BinaryTrieNode;

/* Allocate a zero-initialized node; stop if memory allocation fails. */
BinaryTrieNode *trie_create_node(void) {
    BinaryTrieNode *node = (BinaryTrieNode *)calloc(1, sizeof(BinaryTrieNode));
    if (!node) {
        perror("calloc failed");
        exit(EXIT_FAILURE);
    }
    node->is_end = false;
    node->left = NULL;
    node->right = NULL;
    return node;
}

/* Return the address of the child pointer selected by a bit. */
static BinaryTrieNode **next_child_slot(BinaryTrieNode *node, uint8_t bit) {
    return (bit == 0) ? &node->left : &node->right;
}

/* Follow or create one node per bit, then mark the final path as a key. */
void trie_insert(BinaryTrieNode *root, const uint8_t *bits, size_t len) {
    if (!root || (!bits && len > 0)) {
        return;
    }

    BinaryTrieNode *curr = root;
    for (size_t i = 0; i < len; i++) {
        uint8_t bit = (bits[i] != 0) ? 1 : 0;
        BinaryTrieNode **slot = next_child_slot(curr, bit);
        if (*slot == NULL) {
            *slot = trie_create_node();
        }
        curr = *slot;
    }
    curr->is_end = true;
}

/* Walk an existing path; return NULL as soon as a required child is missing. */
static const BinaryTrieNode *trie_walk(const BinaryTrieNode *root, const uint8_t *bits, size_t len) {
    if (!root || (!bits && len > 0)) {
        return NULL;
    }

    const BinaryTrieNode *curr = root;
    for (size_t i = 0; i < len; i++) {
        uint8_t bit = (bits[i] != 0) ? 1 : 0;
        curr = (bit == 0) ? curr->left : curr->right;
        if (curr == NULL) {
            return NULL;
        }
    }
    return curr;
}

/* An exact match requires both a complete path and its end-of-key marker. */
bool trie_search(const BinaryTrieNode *root, const uint8_t *bits, size_t len) {
    const BinaryTrieNode *node = trie_walk(root, bits, len);
    return (node != NULL && node->is_end);
}

/* A prefix exists if its path is present, even if it is not itself a full key. */
bool trie_starts_with(const BinaryTrieNode *root, const uint8_t *prefix, size_t len) {
    return (trie_walk(root, prefix, len) != NULL);
}

/* A node with no children can be removed once it no longer marks a key. */
static bool has_no_children(const BinaryTrieNode *node) {
    return (node->left == NULL && node->right == NULL);
}

/*
 * Unmark the target key and prune unused nodes while recursion unwinds.
 * The depth check protects the root, which is owned by the caller.
 */
static BinaryTrieNode *trie_delete_rec(BinaryTrieNode *curr, const uint8_t *bits,
                                       size_t len, size_t depth, bool *deleted) {
    if (curr == NULL) {
        return NULL;
    }

    if (depth == len) {
        if (curr->is_end) {
            curr->is_end = false;
            *deleted = true;
        }
        if (has_no_children(curr)) {
            free(curr);
            return NULL;
        }
        return curr;
    }

    uint8_t bit = (bits[depth] != 0) ? 1 : 0;
    if (bit == 0) {
        curr->left = trie_delete_rec(curr->left, bits, len, depth + 1, deleted);
    } else {
        curr->right = trie_delete_rec(curr->right, bits, len, depth + 1, deleted);
    }

    if (depth > 0 && !curr->is_end && has_no_children(curr)) {
        free(curr);
        return NULL;
    }
    return curr;
}

/* Report whether a stored key was removed; invalid input is not modified. */
bool trie_delete(BinaryTrieNode *root, const uint8_t *bits, size_t len) {
    if (!root || (!bits && len > 0)) {
        return false;
    }
    bool deleted = false;
    trie_delete_rec(root, bits, len, 0, &deleted);
    return deleted;
}

/* Print a bit sequence in human-readable form, including an empty sequence. */
static void print_bit_buffer(const uint8_t *buf, size_t len) {
    if (len == 0) {
        printf("<empty>");
        return;
    }
    for (size_t i = 0; i < len; i++) {
        putchar(buf[i] ? '1' : '0');
    }
}

/* Depth-first traversal prints keys in 0-then-1 order. */
static void trie_print_dfs(const BinaryTrieNode *node, uint8_t *buf, size_t depth, bool *any_printed) {
    if (node == NULL || depth > MAX_KEY_BITS) {
        return;
    }
    if (node->is_end) {
        printf("  ");
        print_bit_buffer(buf, depth);
        putchar('\n');
        *any_printed = true;
    }
    if (depth < MAX_KEY_BITS) {
        buf[depth] = 0;
        trie_print_dfs(node->left, buf, depth + 1, any_printed);

        buf[depth] = 1;
        trie_print_dfs(node->right, buf, depth + 1, any_printed);
    }
}

/* Display every stored key, or a message if the trie contains none. */
void trie_print_all(const BinaryTrieNode *root) {
    if (!root) {
        printf("  (empty)\n");
        return;
    }
    uint8_t buf[MAX_KEY_BITS];
    bool any_printed = false;
    trie_print_dfs(root, buf, 0, &any_printed);
    if (!any_printed) {
        printf("  (no keys stored)\n");
    }
}

/* Recursively release all nodes in the trie. */
void trie_free(BinaryTrieNode *root) {
    if (root == NULL) {
        return;
    }
    trie_free(root->left);
    trie_free(root->right);
    free(root);
}

/* Discard the remainder of the current input line. */
static void flush_stdin_line(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* discard leftover characters */
    }
}

/*
 * Read and validate a non-empty string of 0/1 characters, then convert it
 * into the byte-per-bit format used by the trie.
 */
static bool read_bit_key(const char *prompt, uint8_t **out_bits, size_t *out_len) {
    char line[INPUT_BUF_SIZE];
    printf("%s (up to %d bits of 0/1): ", prompt, MAX_KEY_BITS);
    if (!fgets(line, sizeof(line), stdin)) {
        return false;
    }

    size_t len = strlen(line);
    if (len > 0 && line[len - 1] == '\n') {
        line[--len] = '\0';
    } else if (len == sizeof(line) - 1) {
        flush_stdin_line();
        printf("Error: key exceeds maximum length of %d bits.\n", MAX_KEY_BITS);
        return false;
    }

    if (len == 0 || len > MAX_KEY_BITS) {
        printf("Error: enter between 1 and %d bits.\n", MAX_KEY_BITS);
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        if (line[i] != '0' && line[i] != '1') {
            printf("Error: only '0' and '1' are allowed.\n");
            return false;
        }
    }

    uint8_t *bits = (uint8_t *)malloc(len * sizeof(uint8_t));
    if (!bits) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    for (size_t i = 0; i < len; i++) {
        bits[i] = (uint8_t)(line[i] - '0');
    }

    *out_bits = bits;
    *out_len = len;
    return true;
}

/* Interactive menu for inserting, querying, deleting, and displaying keys. */
int main(void) {
    BinaryTrieNode *root = trie_create_node();
    int choice = 0;

    while (1) {
        printf("\n=== Uncompressed Binary Trie Menu ===\n");
        printf("1. Insert key\n");
        printf("2. Search exact key\n");
        printf("3. Check prefix (startsWith)\n");
        printf("4. Delete key\n");
        printf("5. Display all keys\n");
        printf("6. Exit\n");
        printf("Enter choice: ");

        if (scanf("%d", &choice) != 1) {
            printf("Invalid input. Enter a number 1-6.\n");
            flush_stdin_line();
            continue;
        }
        flush_stdin_line();

        uint8_t *bits = NULL;
        size_t len = 0;

        switch (choice) {
            case 1:
                if (read_bit_key("Enter key to insert", &bits, &len)) {
                    trie_insert(root, bits, len);
                    printf("Inserted successfully.\n");
                    free(bits);
                }
                break;

            case 2:
                if (read_bit_key("Enter key to search", &bits, &len)) {
                    printf("Result: %s\n", trie_search(root, bits, len) ? "FOUND" : "NOT FOUND");
                    free(bits);
                }
                break;

            case 3:
                if (read_bit_key("Enter prefix to check", &bits, &len)) {
                    printf("Result: %s\n",
                           trie_starts_with(root, bits, len) ? "PREFIX EXISTS" : "NO PREFIX MATCH");
                    free(bits);
                }
                break;

            case 4:
                if (read_bit_key("Enter key to delete", &bits, &len)) {
                    printf("Result: %s\n", trie_delete(root, bits, len) ? "DELETED" : "KEY NOT FOUND");
                    free(bits);
                }
                break;

            case 5:
                printf("Stored keys:\n");
                trie_print_all(root);
                break;

            case 6:
                trie_free(root);
                printf("Exiting and freeing memory.\n");
                return 0;

            default:
                printf("Invalid choice. Select 1-6.\n");
                break;
        }
    }
}
