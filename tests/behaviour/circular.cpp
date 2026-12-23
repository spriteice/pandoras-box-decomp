// same
struct Context {
    int *start;
    int *write;
};
struct Entry {
    Context *context;
    unsigned key;
    void (*callback)();
    int flags;
};
struct Node {
    Node *next;
    Node *prev;
    Entry *entry;
};
extern Node head;
extern void begin(Context *);
extern void join(Context *, int *);

inline bool usable(Entry *entry) {
    return !(entry->flags & 6) && entry->context->start != entry->context->write;
}

// Both loops end only at the head. A random link faults or leads to another
// random node, so the checker has to learn the head's address from the test.
void walk() {
    Node *node;
    for (node = head.next; node != &head; node = node->next) {
        Entry *entry = node->entry;
        if (entry->callback) {
#ifdef NONMATCHING
            Context *context = entry->context;
            begin(context);
#else
            begin(entry->context);
#endif
            entry->callback();
        }
    }
    node = head.next;
    while (node != &head) {
        Entry *entry = node->entry;
        if (!usable(entry)) {
            node = node->next;
            continue;
        }
#ifdef NONMATCHING
        do {
            node = node->next;
        } while (node != &head && !usable(node->entry));
        if (node != &head) {
            join(entry->context, node->entry->context->start);
        }
#else
        Context *first = entry->context;
        for (node = node->next; node != &head; node = node->next) {
            if (usable(node->entry)) {
                join(first, node->entry->context->start);
                break;
            }
        }
#endif
    }
}
