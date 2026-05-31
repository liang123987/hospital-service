#include <stdlib.h>

#include "queue.h"

void queue_init(Queue *queue) {
    queue->front = NULL;
    queue->rear = NULL;
    queue->size = 0;
}

int queue_is_empty(const Queue *queue) {
    return queue->size == 0;
}

int queue_push(Queue *queue, Patient *patient) {
    QueueNode *node = (QueueNode *)malloc(sizeof(QueueNode));
    if (node == NULL) {
        return 0;
    }
    node->patient = patient;
    node->next = NULL;

    if (queue->rear == NULL) {
        queue->front = node;
        queue->rear = node;
    } else {
        queue->rear->next = node;
        queue->rear = node;
    }
    queue->size++;
    return 1;
}

Patient *queue_pop(Queue *queue) {
    if (queue_is_empty(queue)) {
        return NULL;
    }

    QueueNode *node = queue->front;
    Patient *patient = node->patient;
    queue->front = node->next;
    if (queue->front == NULL) {
        queue->rear = NULL;
    }
    free(node);
    queue->size--;
    return patient;
}

Patient *queue_find_by_queue_no(const Queue *queue, int queueNo) {
    QueueNode *current = queue->front;
    while (current != NULL) {
        if (current->patient->queueNo == queueNo) {
            return current->patient;
        }
        current = current->next;
    }
    return NULL;
}

int queue_remove_by_queue_no(Queue *queue, int queueNo) {
    QueueNode *current = queue->front;
    QueueNode *previous = NULL;

    while (current != NULL) {
        if (current->patient->queueNo == queueNo) {
            if (previous == NULL) {
                queue->front = current->next;
            } else {
                previous->next = current->next;
            }
            if (queue->rear == current) {
                queue->rear = previous;
            }
            free(current);
            queue->size--;
            return 1;
        }
        previous = current;
        current = current->next;
    }
    return 0;
}

int queue_count_before(const Queue *queue, int queueNo) {
    int count = 0;
    QueueNode *current = queue->front;
    while (current != NULL) {
        if (current->patient->queueNo == queueNo) {
            return count;
        }
        count++;
        current = current->next;
    }
    return -1;
}

void queue_clear_nodes(Queue *queue) {
    QueueNode *current = queue->front;
    while (current != NULL) {
        QueueNode *next = current->next;
        free(current);
        current = next;
    }
    queue_init(queue);
}
