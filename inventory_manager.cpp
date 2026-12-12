#include <iostream>
#include <string>
#include <iomanip>
#include <sstream>
#include <stdexcept>
using namespace std;

// Dates use YYYY-MM-DD so ordinary string comparison gives date order.
bool validDate(const string& d) {
    if (d.size() != 10 || d[4] != '-' || d[7] != '-') return false;
    for (int i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (d[i] < '0' || d[i] > '9')) return false;
    int month = stoi(d.substr(5, 2)), day = stoi(d.substr(8, 2));
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

struct Batch {
    string id, expiry;
    int quantity;
    bool expired;
    Batch* next;
    Batch(const string& i, const string& e, int q)
        : id(i), expiry(e), quantity(q), expired(false), next(nullptr) {}
};

struct SKU {
    string id, name;
    int reorderLevel, saleableQuantity, heapIndex;
    Batch* batches;
    SKU* hashNext;
    SKU(const string& i, const string& n, int r)
        : id(i), name(n), reorderLevel(r), saleableQuantity(0),
          heapIndex(-1), batches(nullptr), hashNext(nullptr) {}
};

struct Event {
    int eventId;
    string type, skuId, batchId, expiry;
    int quantity;
    Event* next;
    Event(int e, const string& t, const string& s, const string& b,
          int q, const string& x = "")
        : eventId(e), type(t), skuId(s), batchId(b), expiry(x),
          quantity(q), next(nullptr) {}
};

// Custom hash table with separate chaining.
class HashTable {
    static const int INITIAL_SIZE = 200003;
    int capacity, count;
    SKU** buckets;

    unsigned long long hashKey(const string& key) const {
        unsigned long long h = 1469598103934665603ULL;
        for (unsigned char c : key) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h % capacity;
    }

    void rehash() {
        int oldCapacity = capacity;
        SKU** oldBuckets = buckets;
        capacity *= 2;
        buckets = new SKU*[capacity]();
        for (int i = 0; i < oldCapacity; ++i) {
            SKU* cur = oldBuckets[i];
            while (cur) {
                SKU* next = cur->hashNext;
                unsigned long long index = hashKey(cur->id);
                cur->hashNext = buckets[index];
                buckets[index] = cur;
                cur = next;
            }
        }
        delete[] oldBuckets;
    }

public:
    HashTable() : capacity(INITIAL_SIZE), count(0) {
        buckets = new SKU*[capacity]();
    }
    ~HashTable() {
        for (int i = 0; i < capacity; ++i) {
            SKU* cur = buckets[i];
            while (cur) {
                SKU* next = cur->hashNext;
                delete cur;
                cur = next;
            }
        }
        delete[] buckets;
    }
    SKU* search(const string& id) const {
        unsigned long long index = hashKey(id);
        SKU* cur = buckets[index];
        while (cur) {
            if (cur->id == id) return cur;
            cur = cur->hashNext;
        }
        return nullptr;
    }
    bool insert(const string& id, const string& name, int reorder) {
        if (id.empty() || name.empty() || reorder < 0 || search(id)) return false;
        SKU* item = new SKU(id, name, reorder);
        unsigned long long index = hashKey(id);
        item->hashNext = buckets[index];
        buckets[index] = item;
        ++count;
        if (count > capacity * 0.75) rehash();
        return true;
    }
    int size() const { return count; }
    int bucketCount() const { return capacity; }
    SKU* bucketAt(int i) const { return (i >= 0 && i < capacity) ? buckets[i] : nullptr; }
};

// Batch linked list owned by each SKU.
class BatchList {
public:
    static Batch* find(SKU* sku, const string& batchId) {
        for (Batch* p = sku->batches; p; p = p->next)
            if (p->id == batchId) return p;
        return nullptr;
    }
    static Batch* add(SKU* sku, const string& batchId,
                      const string& expiry, int quantity) {
        if (find(sku, batchId)) return nullptr;
        Batch* b = new Batch(batchId, expiry, quantity);
        b->next = sku->batches;
        sku->batches = b;
        return b;
    }
    static void display(const SKU* sku) {
        cout << "Batches for " << sku->id << ":\n";
        if (!sku->batches) cout << "  (none)\n";
        for (Batch* p = sku->batches; p; p = p->next)
            cout << "  " << p->id << " expiry=" << p->expiry
                 << " quantity=" << p->quantity
                 << (p->expired ? " EXPIRED" : "") << '\n';
    }
    static void destroyAll(SKU* sku) {
        Batch* p = sku->batches;
        while (p) {
            Batch* next = p->next;
            delete p;
            p = next;
        }
        sku->batches = nullptr;
    }
};

// Custom linked-list FIFO queue.
class EventQueue {
    Event* frontNode;
    Event* rearNode;
public:
    EventQueue() : frontNode(nullptr), rearNode(nullptr) {}
    ~EventQueue() {
        while (frontNode) {
            Event* next = frontNode->next;
            delete frontNode;
            frontNode = next;
        }
    }
    void enqueue(Event* e) {
        if (!rearNode) frontNode = rearNode = e;
        else { rearNode->next = e; rearNode = e; }
    }
    Event* dequeue() {
        if (!frontNode) return nullptr;
        Event* e = frontNode;
        frontNode = frontNode->next;
        if (!frontNode) rearNode = nullptr;
        e->next = nullptr;
        return e;
    }
    bool empty() const { return frontNode == nullptr; }
};

// AVL tree ordered by (expiry date, SKU ID, batch ID).
class AVLTree {
    struct Node {
        string expiry, skuId, batchId;
        Batch* batch;
        int height;
        Node *left, *right;
        Node(Batch* b, const string& s)
            : expiry(b->expiry), skuId(s), batchId(b->id), batch(b),
              height(1), left(nullptr), right(nullptr) {}
    };
    Node* root = nullptr;

    static int height(Node* n) { return n ? n->height : 0; }
    static int maxInt(int a, int b) { return a > b ? a : b; }
    static void update(Node* n) {
        n->height = 1 + maxInt(height(n->left), height(n->right));
    }
    static int balance(Node* n) { return n ? height(n->left)-height(n->right) : 0; }
    static bool lessKey(const string& e1, const string& s1, const string& b1,
                        const string& e2, const string& s2, const string& b2) {
        if (e1 != e2) return e1 < e2;
        if (s1 != s2) return s1 < s2;
        return b1 < b2;
    }
    static Node* rotateRight(Node* y) {
        Node* x = y->left; Node* t = x->right;
        x->right = y; y->left = t;
        update(y); update(x); return x;
    }
    static Node* rotateLeft(Node* x) {
        Node* y = x->right; Node* t = y->left;
        y->left = x; x->right = t;
        update(x); update(y); return y;
    }
    static Node* insertNode(Node* n, Batch* b, const string& sku) {
        if (!n) return new Node(b, sku);
        if (lessKey(b->expiry, sku, b->id, n->expiry, n->skuId, n->batchId))
            n->left = insertNode(n->left, b, sku);
        else if (lessKey(n->expiry, n->skuId, n->batchId, b->expiry, sku, b->id))
            n->right = insertNode(n->right, b, sku);
        else return n;
        update(n);
        int bf = balance(n);
        if (bf > 1 && lessKey(b->expiry, sku, b->id,
                              n->left->expiry, n->left->skuId, n->left->batchId))
            return rotateRight(n);
        if (bf < -1 && lessKey(n->right->expiry, n->right->skuId, n->right->batchId,
                               b->expiry, sku, b->id))
            return rotateLeft(n);
        if (bf > 1) { n->left = rotateLeft(n->left); return rotateRight(n); }
        if (bf < -1) { n->right = rotateRight(n->right); return rotateLeft(n); }
        return n;
    }
    static Node* minNode(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }
    static Node* deleteNode(Node* n, const string& e,
                            const string& s, const string& b) {
        if (!n) return nullptr;
        if (lessKey(e,s,b,n->expiry,n->skuId,n->batchId))
            n->left = deleteNode(n->left,e,s,b);
        else if (lessKey(n->expiry,n->skuId,n->batchId,e,s,b))
            n->right = deleteNode(n->right,e,s,b);
        else {
            if (!n->left || !n->right) {
                Node* child = n->left ? n->left : n->right;
                delete n;
                return child;
            }
            Node* successor = minNode(n->right);
            n->expiry = successor->expiry;
            n->skuId = successor->skuId;
            n->batchId = successor->batchId;
            n->batch = successor->batch;
            n->right = deleteNode(n->right, successor->expiry,
                                  successor->skuId, successor->batchId);
        }
        update(n);
        int bf = balance(n);
        if (bf > 1 && balance(n->left) >= 0) return rotateRight(n);
        if (bf > 1 && balance(n->left) < 0) {
            n->left = rotateLeft(n->left); return rotateRight(n);
        }
        if (bf < -1 && balance(n->right) <= 0) return rotateLeft(n);
        if (bf < -1 && balance(n->right) > 0) {
            n->right = rotateRight(n->right); return rotateLeft(n);
        }
        return n;
    }
    static void rangePrint(Node* n, const string& from, const string& to) {
        if (!n) return;
        if (n->expiry >= from) rangePrint(n->left, from, to);
        if (n->expiry >= from && n->expiry <= to)
            cout << "  SKU=" << n->skuId << " Batch=" << n->batchId
                 << " Expiry=" << n->expiry
                 << " Qty=" << n->batch->quantity << '\n';
        if (n->expiry <= to) rangePrint(n->right, from, to);
    }
    static void expireBefore(Node*& n, const string& today, HashTable& table) {
        if (!n) return;
        expireBefore(n->left, today, table);
        expireBefore(n->right, today, table);
        if (n->expiry < today) {
            SKU* sku = table.search(n->skuId);
            if (sku && n->batch && !n->batch->expired) {
                sku->saleableQuantity -= n->batch->quantity;
                if (sku->saleableQuantity < 0) sku->saleableQuantity = 0;
                n->batch->expired = true;
            }
        }
    }
    struct ExpiredKey { string expiry, skuId, batchId; };
    static void collectExpired(Node* n, const string& today,
                               ExpiredKey* keys, int& count, int capacity) {
        if (!n) return;
        collectExpired(n->left, today, keys, count, capacity);
        if (n->expiry < today && count < capacity)
            keys[count++] = {n->expiry,n->skuId,n->batchId};
        collectExpired(n->right, today, keys, count, capacity);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
public:
    ~AVLTree() { destroy(root); }
    void insert(Batch* b, const string& sku) {
        root = insertNode(root, b, sku);
    }
    void remove(Batch* b, const string& sku) {
        root = deleteNode(root, b->expiry, sku, b->id);
    }
    void showRange(const string& from, const string& to) const {
        rangePrint(root, from, to);
    }
    void processExpired(const string& today, HashTable& table) {
        int cap = 16, n = 0;
        ExpiredKey* keys = new ExpiredKey[cap];
        // Count first, then allocate an exact-sized array.
        countExpired(root, today, n);
        delete[] keys;
        cap = n > 0 ? n : 1;
        keys = new ExpiredKey[cap];
        n = 0;
        collectExpired(root, today, keys, n, cap);
        for (int i=0; i<n; ++i) {
            SKU* sku = table.search(keys[i].skuId);
            if (sku) {
                Batch* b = BatchList::find(sku, keys[i].batchId);
                if (b && !b->expired) {
                    sku->saleableQuantity -= b->quantity;
                    if (sku->saleableQuantity < 0) sku->saleableQuantity = 0;
                    b->expired = true;
                }
            }
            root = deleteNode(root, keys[i].expiry, keys[i].skuId, keys[i].batchId);
        }
        delete[] keys;
    }
    static void countExpired(Node* n, const string& today, int& count) {
        if (!n) return;
        countExpired(n->left,today,count);
        if (n->expiry < today) ++count;
        countExpired(n->right,today,count);
    }
};

// Custom indexed Max-Heap; each SKU has at most one heap entry.
class MaxHeap {
    SKU** data;
    int count, capacity;
    bool higher(SKU* a, SKU* b) const {
        int da = a->reorderLevel - a->saleableQuantity;
        int db = b->reorderLevel - b->saleableQuantity;
        if (da != db) return da > db;
        return a->id < b->id; // deterministic tie-break
    }
    void swapAt(int i, int j) {
        SKU* t = data[i]; data[i] = data[j]; data[j] = t;
        data[i]->heapIndex = i; data[j]->heapIndex = j;
    }
    void up(int i) {
        while (i > 0) {
            int p = (i-1)/2;
            if (!higher(data[i], data[p])) break;
            swapAt(i,p); i=p;
        }
    }
    void down(int i) {
        while (true) {
            int l=2*i+1, r=2*i+2, best=i;
            if (l<count && higher(data[l],data[best])) best=l;
            if (r<count && higher(data[r],data[best])) best=r;
            if (best==i) break;
            swapAt(i,best); i=best;
        }
    }
    void ensureCapacity() {
        if (count < capacity) return;
        int newCap = capacity * 2;
        SKU** next = new SKU*[newCap];
        for (int i=0;i<count;++i) next[i]=data[i];
        delete[] data; data=next; capacity=newCap;
    }
public:
    MaxHeap() : count(0), capacity(16) { data=new SKU*[capacity]; }
    ~MaxHeap() { delete[] data; }
    void update(SKU* sku) {
        int deficit=sku->reorderLevel-sku->saleableQuantity;
        if (deficit <= 0) { remove(sku); return; }
        if (sku->heapIndex == -1) {
            ensureCapacity();
            data[count]=sku; sku->heapIndex=count; up(count); ++count;
        } else {
            int i=sku->heapIndex;
            up(i);
            down(sku->heapIndex);
        }
    }
    void remove(SKU* sku) {
        int i=sku->heapIndex;
        if (i<0 || i>=count) return;
        int last=count-1;
        swapAt(i,last);
        data[last]->heapIndex=-1;
        --count;
        if (i<count) {
            SKU* moved = data[i];
            up(i);
            down(moved->heapIndex);
        }
    }
    SKU* peek() const { return count ? data[0] : nullptr; }
    SKU* extractMax() {
        if (!count) return nullptr;
        SKU* result=data[0];
        remove(result);
        return result;
    }
    void display() const {
        if (!count) { cout << "No replenishment tasks.\n"; return; }
        cout << "Replenishment priority (highest deficit first):\n";
        for (int i=0;i<count;++i)
            cout << "  SKU=" << data[i]->id
                 << " deficit=" << data[i]->reorderLevel-data[i]->saleableQuantity
                 << " stock=" << data[i]->saleableQuantity
                 << " reorderLevel=" << data[i]->reorderLevel << '\n';
    }
    bool contains(SKU* sku) const { return sku->heapIndex != -1; }
};

class InventoryManager {
    HashTable products;
    EventQueue events;
    AVLTree expiryIndex;
    MaxHeap replenishment;
    int nextEventId=1;
    string simulationDate;

    void refresh(SKU* sku) { replenishment.update(sku); }

    bool applyReceipt(const string& skuId, const string& batchId,
                      int qty, const string& expiry) {
        SKU* sku=products.search(skuId);
        if (!sku) { cout << "Rejected: unknown SKU.\n"; return false; }
        if (qty<=0 || !validDate(expiry)) {
            cout << "Rejected: quantity must be positive and expiry date valid.\n";
            return false;
        }
        if (BatchList::find(sku,batchId)) {
            cout << "Rejected: duplicate batch ID for this SKU.\n"; return false;
        }
        Batch* b=BatchList::add(sku,batchId,expiry,qty);
        if (expiry >= simulationDate) {
            sku->saleableQuantity += qty;
            expiryIndex.insert(b,skuId);
        } else {
            b->expired=true;
        }
        refresh(sku);
        cout << "Receipt processed.\n";
        return true;
    }

    bool applySale(const string& skuId, int qty) {
        SKU* sku=products.search(skuId);
        if (!sku) { cout << "Rejected: unknown SKU.\n"; return false; }
        if (qty<=0) { cout << "Rejected: sale quantity must be positive.\n"; return false; }
        if (qty>sku->saleableQuantity) {
            cout << "Rejected: insufficient saleable stock.\n"; return false;
        }
        int remaining=qty;
        // FEFO: scan for the earliest eligible batch each time.
        while (remaining>0) {
            Batch* earliest=nullptr;
            for (Batch* b=sku->batches;b;b=b->next) {
                if (!b->expired && b->quantity>0 && b->expiry>=simulationDate &&
                    (!earliest || b->expiry<earliest->expiry ||
                     (b->expiry==earliest->expiry && b->id<earliest->id)))
                    earliest=b;
            }
            if (!earliest) {
                cout << "Error: stock records are inconsistent.\n"; return false;
            }
            int used = earliest->quantity < remaining ? earliest->quantity : remaining;
            earliest->quantity -= used;
            remaining -= used;
            if (earliest->quantity==0) expiryIndex.remove(earliest,skuId);
        }
        sku->saleableQuantity -= qty;
        refresh(sku);
        cout << "Sale processed using FEFO batch order.\n";
        return true;
    }

    bool applyReturn(const string& skuId, const string& batchId, int qty) {
        SKU* sku=products.search(skuId);
        if (!sku) { cout << "Rejected: unknown SKU.\n"; return false; }
        Batch* b=BatchList::find(sku,batchId);
        if (!b) { cout << "Rejected: unknown batch.\n"; return false; }
        if (qty<=0) { cout << "Rejected: return quantity must be positive.\n"; return false; }
        if (b->expired || b->expiry<simulationDate) {
            cout << "Rejected: expired batch cannot be returned to saleable stock.\n";
            return false;
        }
        bool wasEmpty=(b->quantity==0);
        b->quantity += qty;
        if (wasEmpty) expiryIndex.insert(b,skuId);
        sku->saleableQuantity += qty;
        refresh(sku);
        cout << "Return processed.\n";
        return true;
    }

public:
    explicit InventoryManager(const string& today) : simulationDate(today) {
        if (!validDate(today)) throw invalid_argument("Invalid simulation date");
    }

    ~InventoryManager() {
        // Batch records are owned by SKU records; destroy them before HashTable.
        // HashTable is destroyed after this destructor body.
        // This traversal is provided by the hash table below through allBuckets().
        for (int i=0; i<products.bucketCount(); ++i) {
            for (SKU* s=products.bucketAt(i); s; s=s->hashNext)
                BatchList::destroyAll(s);
        }
    }

    bool addSKU(const string& id,const string& name,int reorder) {
        if (!products.insert(id,name,reorder)) {
            cout << "Rejected: invalid or duplicate SKU.\n"; return false;
        }
        cout << "SKU added.\n"; return true;
    }
    void queueReceipt(const string& s,const string& b,int q,const string& e) {
        events.enqueue(new Event(nextEventId++,"RECEIPT",s,b,q,e));
    }
    void queueSale(const string& s,int q) {
        events.enqueue(new Event(nextEventId++,"SALE",s,"",q));
    }
    void queueReturn(const string& s,const string& b,int q) {
        events.enqueue(new Event(nextEventId++,"RETURN",s,b,q));
    }
    void processEvents() {
        while (!events.empty()) {
            Event* e=events.dequeue();
            cout << "\nEvent #" << e->eventId << " " << e->type << ": ";
            if (e->type=="RECEIPT") applyReceipt(e->skuId,e->batchId,e->quantity,e->expiry);
            else if (e->type=="SALE") applySale(e->skuId,e->quantity);
            else if (e->type=="RETURN") applyReturn(e->skuId,e->batchId,e->quantity);
            delete e;
        }
    }
    void processExpiry() {
        expiryIndex.processExpired(simulationDate,products);
        for (int i=0; i<products.bucketCount(); ++i)
            for (SKU* s=products.bucketAt(i); s; s=s->hashNext)
                refresh(s);
        cout << "Expired batches processed for " << simulationDate << ".\\n";
    }
    void showSKU(const string& id) const {
        SKU* s=products.search(id);
        if (!s) { cout << "SKU not found.\n"; return; }
        cout << "SKU " << s->id << " (" << s->name << ")"
             << " saleable=" << s->saleableQuantity
             << " reorderLevel=" << s->reorderLevel << '\n';
        BatchList::display(s);
    }
    void showExpiryRange(const string& from,const string& to) const {
        if (!validDate(from)||!validDate(to)||from>to) {
            cout << "Invalid expiry date range.\n"; return;
        }
        cout << "Expiry records from " << from << " to " << to << ":\n";
        expiryIndex.showRange(from,to);
    }
    void showReplenishment() const { replenishment.display(); }
};

int main() {
    InventoryManager manager("2026-12-12");

    cout << "=== Inventory Expiry and Replenishment Manager ===\n";
    manager.addSKU("SKU1001","Rice",50);
    manager.addSKU("SKU1002","Cooking Oil",30);

    // Deterministic demonstration events.
    manager.queueReceipt("SKU1001","BATCH-A",40,"2026-12-20");
    manager.queueReceipt("SKU1001","BATCH-B",35,"2026-12-15");
    manager.queueReceipt("SKU1002","BATCH-C",20,"2026-12-10"); // already expired
    manager.queueReceipt("SKU1002","BATCH-D",60,"2027-01-15");
    manager.processEvents();

    cout << "\n=== Inventory after receipts ===\n";
    manager.showSKU("SKU1001");
    manager.showSKU("SKU1002");

    cout << "\n=== Expiry report ===\n";
    manager.showExpiryRange("2026-12-12","2026-12-31");

    cout << "\n=== Sale demonstration ===\n";
    manager.queueSale("SKU1001",45);
    manager.processEvents();
    manager.showSKU("SKU1001");

    cout << "\n=== Return demonstration ===\n";
    manager.queueReturn("SKU1001","BATCH-B",10);
    manager.processEvents();
    manager.showSKU("SKU1001");

    cout << "\n=== Replenishment priority ===\n";
    manager.showReplenishment();

    cout << "\n=== Invalid sale demonstration ===\n";
    manager.queueSale("SKU1001",1000);
    manager.processEvents();

    return 0;
}
