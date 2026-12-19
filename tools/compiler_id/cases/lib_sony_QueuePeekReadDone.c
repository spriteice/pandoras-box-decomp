// @addr 0x294D00 @size 0x40
// Increment a byte pointer and branch on ring buffer wraparound.
struct Queue {
    int size;
    int count;
    char *read;
    char *write;
    char data[1];
};

void QueuePeekReadDone(struct Queue *queue) {
    queue->count--;
    if (++queue->read == queue->data + queue->size) {
        queue->read = queue->data;
    }
}
