
#ifndef DATASTRUCTURES_H
#define DATASTRUCTURES_H

#include <string>
#include <cstddef>

//  DynArray<T> 
template <typename T>
class DynArray {
private:
    T* data;
    int count;
    int capacity;

    void grow() {
        int newCap = (capacity == 0) ? 4 : capacity * 2;
        T* bigger = new T[newCap];
        for (int i = 0; i < count; i++) bigger[i] = data[i];
        delete[] data;
        data = bigger;
        capacity = newCap;
    }
    void copyFrom(const DynArray& o) {
        if (o.capacity == 0) return;
        data = new T[o.capacity];
        capacity = o.capacity;
        count = o.count;
        for (int i = 0; i < count; i++) data[i] = o.data[i];
    }

public:
    DynArray() : data(NULL), count(0), capacity(0) {}
    DynArray(const DynArray& o) : data(NULL), count(0), capacity(0) { copyFrom(o); }
    DynArray& operator=(const DynArray& o) {
        if (this != &o) {
            delete[] data;
            data = NULL; count = 0; capacity = 0;
            copyFrom(o);
        }
        return *this;
    }
    ~DynArray() { delete[] data; }

    void push(const T& v) {
        if (count == capacity) grow();
        data[count++] = v;
    }
    T& operator[](int i) { return data[i]; }
    const T& operator[](int i) const { return data[i]; }
    int size() const { return count; }
    bool isEmpty() const { return count == 0; }
    void popBack() { if (count > 0) count--; }
    T* raw() { return data; }
    void clear() {                       // releases memory so old objects die
        delete[] data;
        data = NULL; count = 0; capacity = 0;
    }
};


//  LinkedList<T> : singly linked list with tail pointer
//  Used for graph adjacency lists and reconstructed routes.

template <typename T>
class LinkedList {
private:
    struct ListNode {
        T data;
        ListNode* next;
        ListNode(const T& d) : data(d), next(NULL) {}
    };
    ListNode* head;
    ListNode* tail;
    int count;

    void copyFrom(const LinkedList& o) {
        for (ListNode* c = o.head; c != NULL; c = c->next) pushBack(c->data);
    }

public:
    // Simple forward cursor:  for (It i = list.begin(); i.valid(); i.next())
    class Iterator {
    private:
        ListNode* cur;
    public:
        Iterator(ListNode* n) : cur(n) {}
        bool valid() const { return cur != NULL; }
        T& value() const { return cur->data; }
        void next() { cur = cur->next; }
    };

    LinkedList() : head(NULL), tail(NULL), count(0) {}
    LinkedList(const LinkedList& o) : head(NULL), tail(NULL), count(0) { copyFrom(o); }
    LinkedList& operator=(const LinkedList& o) {
        if (this != &o) { clear(); copyFrom(o); }
        return *this;
    }
    ~LinkedList() { clear(); }

    void pushBack(const T& v) {
        ListNode* n = new ListNode(v);
        if (tail == NULL) head = tail = n;
        else { tail->next = n; tail = n; }
        count++;
    }
    void pushFront(const T& v) {
        ListNode* n = new ListNode(v);
        n->next = head;
        head = n;
        if (tail == NULL) tail = n;
        count++;
    }
    bool popFront(T& out) {
        if (head == NULL) return false;
        ListNode* old = head;
        out = old->data;
        head = head->next;
        if (head == NULL) tail = NULL;
        delete old;
        count--;
        return true;
    }
    T& front() { return head->data; }          // caller must check isEmpty()

    void clear() {
        while (head != NULL) {
            ListNode* nx = head->next;
            delete head;
            head = nx;
        }
        tail = NULL;
        count = 0;
    }
    int size() const { return count; }
    bool isEmpty() const { return count == 0; }
    Iterator begin() const { return Iterator(head); }
};


//  Queue<T> : FIFO built on LinkedList 
//  Models the line at an exit gate, and drives BFS.
template <typename T>
class Queue {
private:
    LinkedList<T> items;
public:
    void enqueue(const T& v) { items.pushBack(v); }
    bool dequeue(T& out) { return items.popFront(out); }
    T& frontRef() { return items.front(); }    // caller must check isEmpty()
    bool isEmpty() const { return items.isEmpty(); }
};

//  PriorityQueue<T> : binary heap stored in a DynArray.
//  The comparator says whether a should come out BEFORE b.
//  Used by Dijkstra (closest node first) and rescue dispatch (most urgent).
template <typename T>
class PriorityQueue {
public:
    typedef bool (*Before)(const T&, const T&);
private:
    DynArray<T> heap;
    Before before;

    void swapAt(int a, int b) { T t = heap[a]; heap[a] = heap[b]; heap[b] = t; }
    void siftUp(int i) {
        while (i > 0) {
            int p = (i - 1) / 2;
            if (before(heap[i], heap[p])) { swapAt(i, p); i = p; }
            else break;
        }
    }
    void siftDown(int i) {
        int n = heap.size();
        while (true) {
            int l = 2 * i + 1, r = 2 * i + 2, best = i;
            if (l < n && before(heap[l], heap[best])) best = l;
            if (r < n && before(heap[r], heap[best])) best = r;
            if (best == i) break;
            swapAt(i, best);
            i = best;
        }
    }
public:
    PriorityQueue(Before b) : before(b) {}
    void push(const T& v) { heap.push(v); siftUp(heap.size() - 1); }
    bool pop(T& out) {
        int n = heap.size();
        if (n == 0) return false;
        out = heap[0];
        heap[0] = heap[n - 1];
        heap.popBack();
        if (heap.size() > 0) siftDown(0);
        return true;
    }
    bool isEmpty() const { return heap.isEmpty(); }
};

//  HashTable : string -> int, separate chaining, automatic rehashing
//  (load factor > 0.75 doubles the bucket array)
class HashTable {
private:
    struct Entry {
        std::string key;
        int value;
        Entry() : value(0) {}
        Entry(const std::string& k, int v) : key(k), value(v) {}
    };
    LinkedList<Entry>* buckets;
    int capacity;
    int count;
    int rehashes;

    static unsigned long hashString(const std::string& s) {  
        unsigned long h = 5381;
        for (size_t i = 0; i < s.size(); i++) h = h * 33 + (unsigned char)s[i];
        return h;
    }
    int slot(const std::string& key, int cap) const {
        return (int)(hashString(key) % (unsigned long)cap);
    }
    void allocate(int cap) {
        buckets = new LinkedList<Entry>[cap];
        capacity = cap;
        count = 0;
    }
    void rehash() {
        LinkedList<Entry>* old = buckets;
        int oldCap = capacity;
        int kept = count;
        allocate(oldCap * 2 + 1);
        for (int i = 0; i < oldCap; i++) {
            for (LinkedList<Entry>::Iterator it = old[i].begin(); it.valid(); it.next())
                buckets[slot(it.value().key, capacity)].pushBack(it.value());
        }
        count = kept;
        delete[] old;
        rehashes++;
    }
    void copyFrom(const HashTable& o) {
        allocate(o.capacity);
        for (int i = 0; i < o.capacity; i++) buckets[i] = o.buckets[i];
        count = o.count;
        rehashes = o.rehashes;
    }

public:
    HashTable() : buckets(NULL), capacity(0), count(0), rehashes(0) { allocate(8); }
    HashTable(const HashTable& o) : buckets(NULL), capacity(0), count(0), rehashes(0) { copyFrom(o); }
    HashTable& operator=(const HashTable& o) {
        if (this != &o) { delete[] buckets; copyFrom(o); }
        return *this;
    }
    ~HashTable() { delete[] buckets; }

    bool insert(const std::string& key, int value) {         // true if key was new
        int s = slot(key, capacity);
        for (LinkedList<Entry>::Iterator it = buckets[s].begin(); it.valid(); it.next()) {
            if (it.value().key == key) { it.value().value = value; return false; }
        }
        if ((count + 1) * 4 > capacity * 3) { rehash(); s = slot(key, capacity); }
        buckets[s].pushBack(Entry(key, value));
        count++;
        return true;
    }
    bool find(const std::string& key, int& value) const {
        int s = slot(key, capacity);
        for (LinkedList<Entry>::Iterator it = buckets[s].begin(); it.valid(); it.next()) {
            if (it.value().key == key) { value = it.value().value; return true; }
        }
        return false;
    }
    bool contains(const std::string& key) const { int v; return find(key, v); }
    void clear() { delete[] buckets; allocate(8); rehashes = 0; }
    int size() const { return count; }
    int bucketCount() const { return capacity; }
    int rehashCount() const { return rehashes; }
};

//  Sorting (recursive) and searching templates
//  `before(a,b)` must return true when a belongs strictly before b.
template <typename T>
void mergeSortRange(T* a, T* tmp, int lo, int hi, bool (*before)(const T&, const T&)) {
    if (lo >= hi) return;
    int mid = lo + (hi - lo) / 2;
    mergeSortRange(a, tmp, lo, mid, before);
    mergeSortRange(a, tmp, mid + 1, hi, before);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (before(a[j], a[i])) tmp[k++] = a[j++];     // stable: left wins ties
        else tmp[k++] = a[i++];
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi) tmp[k++] = a[j++];
    for (int x = lo; x <= hi; x++) a[x] = tmp[x];
}

template <typename T>
void mergeSort(DynArray<T>& arr, bool (*before)(const T&, const T&)) {
    int n = arr.size();
    if (n < 2) return;
    T* tmp = new T[n];
    mergeSortRange(arr.raw(), tmp, 0, n - 1, before);
    delete[] tmp;
}

template <typename T>
void quickSortRange(T* a, int lo, int hi, bool (*before)(const T&, const T&)) {
    int i = lo, j = hi;
    T pivot = a[lo + (hi - lo) / 2];
    while (i <= j) {
        while (before(a[i], pivot)) i++;
        while (before(pivot, a[j])) j--;
        if (i <= j) { T t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; }
    }
    if (lo < j) quickSortRange(a, lo, j, before);
    if (i < hi) quickSortRange(a, i, hi, before);
}

template <typename T>
void quickSort(DynArray<T>& arr, bool (*before)(const T&, const T&)) {
    int n = arr.size();
    if (n < 2) return;
    quickSortRange(arr.raw(), 0, n - 1, before);
}

// cmp(item, key) returns <0, 0, >0.   `steps` reports comparisons made.
template <typename T, typename K>
int linearSearch(const DynArray<T>& a, const K& key, int (*cmp)(const T&, const K&), int& steps) {
    steps = 0;
    for (int i = 0; i < a.size(); i++) {
        steps++;
        if (cmp(a[i], key) == 0) return i;
    }
    return -1;
}

template <typename T, typename K>      // array must already be sorted by key
int binarySearch(const DynArray<T>& a, const K& key, int (*cmp)(const T&, const K&), int& steps) {
    int lo = 0, hi = a.size() - 1;
    steps = 0;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        steps++;
        int c = cmp(a[mid], key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

#endif
