#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_KEY_BITS 100
#define INPUT_BUF_SIZE 105 /* 100 bits + '\n' + '\0' + margin */

typedef struct BinTrieNode {
    uint8_t *bits;          /* Compressed bit segment (each element is 0 or 1) */
    size_t len;             /* Number of bits in this node's segment */
    bool is_end;            /* True if a stored key ends at this node */
    struct BinTrieNode *left;   /* Child branch starting with bit 0 */
    struct BinTrieNode *right;  /* Child branch starting with bit 1 */
} BinTrieNode;

static uint8_t *copy_bits(const uint8_t *src, size_t len) {
    if (len == 0) {
        return NULL;
    }
    uint8_t *dst = (uint8_t *)malloc(len * sizeof(uint8_t));
    if (!dst) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    memcpy(dst, src, len * sizeof(uint8_t));
    return dst;
}

static uint8_t *concat_bits(const uint8_t *a, size_t len_a,
                            const uint8_t *b, size_t len_b,
                            size_t *out_len) {
    size_t total = len_a + len_b;
    *out_len = total;
    if (total == 0) {
        return NULL;
    }
    uint8_t *out = (uint8_t *)malloc(total * sizeof(uint8_t));
    if (!out) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    if (len_a > 0) {
        memcpy(out, a, len_a * sizeof(uint8_t));
    }
    if (len_b > 0) {
        memcpy(out + len_a, b, len_b * sizeof(uint8_t));
    }
    return out;
}

BinTrieNode *trie_create_node(const uint8_t *bits, size_t len, bool is_end) {
    BinTrieNode *node = (BinTrieNode *)calloc(1, sizeof(BinTrieNode));
    if (!node) {
        perror("calloc failed");
        exit(EXIT_FAILURE);
    }
    node->bits = copy_bits(bits, len);
    node->len = len;
    node->is_end = is_end;
    node->left = NULL;
    node->right = NULL;
    return node;
}

static BinTrieNode **child_slot(BinTrieNode *parent, uint8_t bit) {
    return (bit == 0) ? &parent->left : &parent->right;
}

static size_t common_prefix_len(const uint8_t *a, size_t a_len,
                                const uint8_t *b, size_t b_len) {
    size_t i = 0;
    size_t limit = (a_len < b_len) ? a_len : b_len;
    while (i < limit && a[i] == b[i]) {
        i++;
    }
    return i;
}

static void trie_insert_at(BinTrieNode **curr_ptr, const uint8_t *key,
                           size_t key_len, size_t pos) {
    BinTrieNode *curr = *curr_ptr;
    size_t rem_len = key_len - pos;

    if (curr == NULL) {
        *curr_ptr = trie_create_node(key + pos, rem_len, true);
        return;
    }

    size_t match = common_prefix_len(curr->bits, curr->len, key + pos, rem_len);

    if (match == curr->len) {
        size_t next_pos = pos + match;
        if (next_pos == key_len) {
            curr->is_end = true;
            return;
        }
        trie_insert_at(child_slot(curr, key[next_pos]), key, key_len, next_pos);
        return;
    }

    /* Partial match: split node at `match` */
    BinTrieNode *split = trie_create_node(curr->bits, match, false);

    uint8_t old_branch_bit = curr->bits[match];
    size_t old_rem_len = curr->len - match;
    uint8_t *old_rem_bits = copy_bits(curr->bits + match, old_rem_len);

    free(curr->bits);
    curr->bits = old_rem_bits;
    curr->len = old_rem_len;
    *child_slot(split, old_branch_bit) = curr;

    size_t new_pos = pos + match;
    if (new_pos == key_len) {
        split->is_end = true;
    } else {
        uint8_t new_branch_bit = key[new_pos];
        *child_slot(split, new_branch_bit) =
            trie_create_node(key + new_pos, key_len - new_pos, true);
    }

    *curr_ptr = split;
}

void trie_insert(BinTrieNode **root_ptr, const uint8_t *key, size_t key_len) {
    if (!root_ptr || (!key && key_len > 0)) {
        return;
    }
    if (*root_ptr == NULL) {
        *root_ptr = trie_create_node(NULL, 0, false);
    }
    if (key_len == 0) {
        (*root_ptr)->is_end = true;
        return;
    }
    trie_insert_at(child_slot(*root_ptr, key[0]), key, key_len, 0);
}

static const BinTrieNode *trie_walk_prefix(const BinTrieNode *root, const uint8_t *prefix,
                                          size_t prefix_len, bool *exact_node_boundary) {
    *exact_node_boundary = true;
    if (!root) {
        return NULL;
    }
    if (prefix_len == 0) {
        return root;
    }

    const BinTrieNode *curr = (prefix[0] == 0) ? root->left : root->right;
    size_t pos = 0;

    while (curr != NULL) {
        size_t i = 0;
        while (i < curr->len && pos < prefix_len) {
            if (curr->bits[i] != prefix[pos]) {
                return NULL;
            }
            i++;
            pos++;
        }

        if (pos == prefix_len) {
            *exact_node_boundary = (i == curr->len);
            return curr;
        }

        curr = (prefix[pos] == 0) ? curr->left : curr->right;
    }

    return NULL;
}

bool trie_search(const BinTrieNode *root, const uint8_t *key, size_t key_len) {
    if (!root || (!key && key_len > 0)) {
        return false;
    }
    if (key_len == 0) {
        return root->is_end;
    }
    bool exact_boundary = false;
    const BinTrieNode *node = trie_walk_prefix(root, key, key_len, &exact_boundary);
    return (node != NULL && exact_boundary && node->is_end);
}

bool trie_starts_with(const BinTrieNode *root, const uint8_t *prefix, size_t prefix_len) {
    if (!root || (!prefix && prefix_len > 0)) {
        return false;
    }
    if (prefix_len == 0) {
        return true;
    }
    bool exact_boundary = false;
    return (trie_walk_prefix(root, prefix, prefix_len, &exact_boundary) != NULL);
}

static BinTrieNode *compress_if_needed(BinTrieNode *node) {
    if (node == NULL || node->is_end) {
        return node;
    }
    int child_count = (node->left != NULL ? 1 : 0) + (node->right != NULL ? 1 : 0);
    if (child_count == 0) {
        free(node->bits);
        free(node);
        return NULL;
    }
    if (child_count == 1) {
        BinTrieNode *only_child = (node->left != NULL) ? node->left : node->right;
        size_t merged_len = 0;
        uint8_t *merged_bits = concat_bits(node->bits, node->len,
                                           only_child->bits, only_child->len,
                                           &merged_len);
        free(only_child->bits);
        only_child->bits = merged_bits;
        only_child->len = merged_len;

        free(node->bits);
        free(node);
        return only_child;
    }
    return node;
}

static BinTrieNode *trie_delete_at(BinTrieNode *curr, const uint8_t *key,
                                   size_t key_len, size_t pos, bool *deleted) {
    if (curr == NULL) {
        return NULL;
    }

    size_t rem_len = key_len - pos;
    if (rem_len < curr->len) {
        return curr;
    }
    for (size_t i = 0; i < curr->len; i++) {
        if (curr->bits[i] != key[pos + i]) {
            return curr;
        }
    }

    size_t next_pos = pos + curr->len;
    if (next_pos == key_len) {
        if (curr->is_end) {
            curr->is_end = false;
            *deleted = true;
        }
    } else {
        if (key[next_pos] == 0) {
            curr->left = trie_delete_at(curr->left, key, key_len, next_pos, deleted);
        } else {
            curr->right = trie_delete_at(curr->right, key, key_len, next_pos, deleted);
        }
    }

    return compress_if_needed(curr);
}

bool trie_delete(BinTrieNode *root, const uint8_t *key, size_t key_len) {
    if (!root || (!key && key_len > 0)) {
        return false;
    }
    bool deleted = false;
    if (key_len == 0) {
        if (root->is_end) {
            root->is_end = false;
            deleted = true;
        }
        return deleted;
    }
    if (key[0] == 0) {
        root->left = trie_delete_at(root->left, key, key_len, 0, &deleted);
    } else {
        root->right = trie_delete_at(root->right, key, key_len, 0, &deleted);
    }
    return deleted;
}

static void print_bits(const uint8_t *buf, size_t len) {
    if (len == 0) {
        printf("<empty>");
        return;
    }
    for (size_t i = 0; i < len; i++) {
        putchar(buf[i] ? '1' : '0');
    }
}

static void trie_print_dfs(const BinTrieNode *node, uint8_t *buf, size_t depth,
                           size_t cap, bool *any_printed) {
    if (node == NULL || depth + node->len > cap) {
        return;
    }
    if (node->len > 0) {
        memcpy(buf + depth, node->bits, node->len * sizeof(uint8_t));
    }
    size_t new_depth = depth + node->len;
    if (node->is_end) {
        printf("  ");
        print_bits(buf, new_depth);
        putchar('\n');
        *any_printed = true;
    }
    trie_print_dfs(node->left, buf, new_depth, cap, any_printed);
    trie_print_dfs(node->right, buf, new_depth, cap, any_printed);
}

void trie_print_all(const BinTrieNode *root, size_t max_bits) {
    if (!root) {
        printf("  (no keys stored)\n");
        return;
    }
    uint8_t *buf = (uint8_t *)malloc(max_bits * sizeof(uint8_t));
    if (!buf) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    bool any_printed = false;
    if (root->is_end) {
        printf("  <empty>\n");
        any_printed = true;
    }
    trie_print_dfs(root->left, buf, 0, max_bits, &any_printed);
    trie_print_dfs(root->right, buf, 0, max_bits, &any_printed);
    if (!any_printed) {
        printf("  (no keys stored)\n");
    }
    free(buf);
}

void trie_free(BinTrieNode *root) {
    if (root == NULL) {
        return;
    }
    trie_free(root->left);
    trie_free(root->right);
    free(root->bits);
    free(root);
}

static void flush_stdin_line(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* discard leftover characters */
    }
}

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

int main(void) {
    BinTrieNode *root = NULL;
    int choice = 0;

    while (1) {
        printf("\n=== Compressed Binary Trie (Patricia) Menu ===\n");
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
                    trie_insert(&root, bits, len);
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
                trie_print_all(root, MAX_KEY_BITS);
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
