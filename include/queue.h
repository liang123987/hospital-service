#ifndef QUEUE_H
#define QUEUE_H

#include "models.h"

void queue_init(Queue *queue);
int queue_is_empty(const Queue *queue);
int queue_push(Queue *queue, Patient *patient);
Patient *queue_pop(Queue *queue);
Patient *queue_find_by_queue_no(const Queue *queue, int queueNo);
int queue_remove_by_queue_no(Queue *queue, int queueNo);
int queue_count_before(const Queue *queue, int queueNo);
void queue_clear_nodes(Queue *queue);

#endif
