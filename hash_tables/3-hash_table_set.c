#include <stdlib.h>
#include <string.h>
#include "hash_tables.h"

/**
 * make_node - creates a new hash node with copies of key and value
 * @key: the key (duplicated)
 * @value: the value (duplicated)
 * @next: the node that will follow the new node
 *
 * Return: pointer to the new node, or NULL if it failed
 */
static hash_node_t *make_node(const char *key, const char *value,
			      hash_node_t *next)
{
	hash_node_t *node;

	node = malloc(sizeof(hash_node_t));
	if (node == NULL)
		return (NULL);

	node->key = strdup(key);
	node->value = strdup(value);
	if (node->key == NULL || node->value == NULL)
	{
		free(node->key);
		free(node->value);
		free(node);
		return (NULL);
	}

	node->next = next;
	return (node);
}

/**
 * hash_table_set - adds or updates an element in a hash table
 * @ht: the hash table
 * @key: the key, cannot be an empty string
 * @value: the value associated with the key (duplicated)
 *
 * Return: 1 if it succeeded, 0 otherwise
 */
int hash_table_set(hash_table_t *ht, const char *key, const char *value)
{
	unsigned long int index;
	hash_node_t *node, *new_node;
	char *value_copy;

	if (ht == NULL || key == NULL || *key == '\0' || value == NULL)
		return (0);

	index = key_index((const unsigned char *)key, ht->size);

	for (node = ht->array[index]; node != NULL; node = node->next)
	{
		if (strcmp(node->key, key) == 0)
		{
			value_copy = strdup(value);
			if (value_copy == NULL)
				return (0);
			free(node->value);
			node->value = value_copy;
			return (1);
		}
	}

	new_node = make_node(key, value, ht->array[index]);
	if (new_node == NULL)
		return (0);

	ht->array[index] = new_node;
	return (1);
}
