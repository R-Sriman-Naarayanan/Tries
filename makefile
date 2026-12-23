.PHONY : binaryTrie
binaryTrie : uncompressed_binary_trie.c
	gcc uncompressed_binary_trie.c -o ./out/uncompressed_binary_trie && ./out/uncompressed_binary_trie

.PHONY : patricia
patricia : compressed_binary_trie.c
	gcc compressed_binary_trie.c -o ./out/compressed_binary_trie && ./out/compressed_binary_trie

