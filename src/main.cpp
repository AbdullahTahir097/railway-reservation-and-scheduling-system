#include <iostream>
#include <string>
#include <fstream>

// the web server is only included when the program is built with -DWEB_SERVER
// the normal console build does not need it
#ifdef WEB_SERVER
#ifdef _WIN32
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#endif
#include "httplib.h"
#include <mutex>
#include <ctime>
#endif

using namespace std;

// read a whole number from the user
// if the user types letters instead, it clears the input and returns -1 (so the program does not get stuck)
int readNumber() {
    int x;
    cin >> x;
    if (cin.fail()) {
        cin.clear();
        cin.ignore(1000, '\n');
        return -1;
    }
    return x;
}

class Train {
public:
    int id;
    string name;
    string source;
    string destination;
    int departure;   // HHMM format, e.g., 1830 means 18:30
    int fare;
    int seats;

    void display() {
        int h = departure / 100;
        int m = departure % 100;
        cout << id << " | " << name << " | " << source << " to " << destination << " | ";
        if (h < 10) cout << "0";
        cout << h << ":";
        if (m < 10) cout << "0";
        cout << m << " | Rs " << fare << " | seats: " << seats << endl;
    }
};

void showAll(Train t[], int n) {
    for (int i = 0; i < n; i++) {
        t[i].display();
    }
}

// bubble sort, earliest departure first
// used bubble sort because number of trains is small, and it is easy to implement
void sortByDeparture(Train t[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (t[j].departure > t[j + 1].departure) {
                Train temp = t[j];
                t[j] = t[j + 1];
                t[j + 1] = temp;
            }
        }
    }
}

// bubble sort, cheapest fare first
void sortByFare(Train t[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (t[j].fare > t[j + 1].fare) {
                Train temp = t[j];
                t[j] = t[j + 1];
                t[j + 1] = temp;
            }
        }
    }
}

// linear search: check every train one by one, returns index or -1
int linearSearch(Train t[], int n, int searchId) {
    for (int i = 0; i < n; i++) {
        if (t[i].id == searchId) {
            return i;
        }
    }
    return -1;
}

// binary search: the array MUST be sorted by id, returns index or -1
int binarySearch(Train t[], int n, int searchId) {
    int low = 0;
    int high = n - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        cout << "  low=" << low << " high=" << high << " mid=" << mid
             << " (id " << t[mid].id << ")" << endl;
        if (t[mid].id == searchId) {
            return mid;
        } else if (t[mid].id < searchId) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return -1;
}

// show all trains that go from one station to another
void searchByRoute(Train t[], int n, string from, string to) {
    bool found = false;
    for (int i = 0; i < n; i++) {
        if (t[i].source == from && t[i].destination == to) {
            t[i].display();
            found = true;
        }
    }
    if (found == false) {
        cout << "No train found for this route" << endl;
    }
}

// one node of the linked list = one ticket
class Ticket {
public:
    int pnr;
    string passengerName;
    int trainId;
    string source;
    string destination;
    int fare;
    string status;      // CONFIRMED or WAITING
    string owner;       // username of the passenger who booked it
    int seat;           // seat number, -1 while the ticket is on the waiting list
    string travelClass; // ECONOMY or BUSINESS
    Ticket* next;
};

// number of buckets in the PNR hash map (a prime number)
const int HASH_SIZE = 101;

// most tickets the sorted views can hold
const int MAX_TICKETS = 500;

// seat map: seats are in rows of 4 (A to D), a train can have up to 100 seats
const int SEAT_ROWS = 25;
const int SEAT_COLS = 4;

// seat number 0, 1, 2, ... becomes a label like 1A, 1B, 1C, 1D, 2A ... (-1 means no seat)
string seatText(int seat) {
    if (seat < 0) {
        return "-";
    }
    return to_string(seat / SEAT_COLS + 1) + (char)('A' + seat % SEAT_COLS);
}

// one node inside a hash bucket: a PNR and a pointer to that ticket
class HashNode {
public:
    int pnr;
    Ticket* ticket;
    HashNode* next;
};

class TicketList {
public:
    Ticket* head;
    HashNode* table[HASH_SIZE];   // hash map: PNR -> ticket, for fast lookup

    TicketList() {
        head = NULL;
        for (int i = 0; i < HASH_SIZE; i++) {
            table[i] = NULL;
        }
    }

    // hash function: turns a PNR into a bucket number
    int hashFunction(int pnr) {
        return pnr % HASH_SIZE;
    }

    // add a PNR and its ticket to the hash map
    void hashInsert(int pnr, Ticket* ticket) {
        int index = hashFunction(pnr);
        HashNode* newNode = new HashNode;
        newNode->pnr = pnr;
        newNode->ticket = ticket;
        newNode->next = table[index];
        table[index] = newNode;
    }

    // find a ticket using the hash map, returns NULL if not found
    Ticket* hashSearch(int pnr) {
        int index = hashFunction(pnr);
        HashNode* temp = table[index];
        while (temp != NULL) {
            if (temp->pnr == pnr) {
                return temp->ticket;
            }
            temp = temp->next;
        }
        return NULL;
    }

    // remove a PNR from the hash map
    void hashRemove(int pnr) {
        int index = hashFunction(pnr);
        HashNode* prev = NULL;
        HashNode* cur = table[index];
        while (cur != NULL) {
            if (cur->pnr == pnr) {
                if (prev == NULL) {
                    table[index] = cur->next;
                } else {
                    prev->next = cur->next;
                }
                delete cur;
                return;
            }
            prev = cur;
            cur = cur->next;
        }
    }

    // print the buckets that are not empty
    void displayHash() {
        cout << "--- PNR hash map (non-empty buckets) ---" << endl;
        for (int i = 0; i < HASH_SIZE; i++) {
            if (table[i] != NULL) {
                cout << "Bucket " << i << ": ";
                HashNode* temp = table[i];
                while (temp != NULL) {
                    cout << temp->pnr;
                    if (temp->next != NULL) cout << " -> ";
                    temp = temp->next;
                }
                cout << endl;
            }
        }
    }

    // add a new ticket at the end of the list
    void addTicket(int pnr, string name, int trainId, string source, string destination, int fare, string status, string owner, int seat, string travelClass) {
        Ticket* newTicket = new Ticket;
        newTicket->pnr = pnr;
        newTicket->passengerName = name;
        newTicket->trainId = trainId;
        newTicket->source = source;
        newTicket->destination = destination;
        newTicket->fare = fare;
        newTicket->status = status;
        newTicket->owner = owner;
        newTicket->seat = seat;
        newTicket->travelClass = travelClass;
        newTicket->next = NULL;

        if (head == NULL) {
            head = newTicket;
        } else {
            Ticket* temp = head;
            while (temp->next != NULL) {
                temp = temp->next;
            }
            temp->next = newTicket;
        }

        // also store it in the hash map
        hashInsert(pnr, newTicket);
    }

    // print every ticket from head to the end
    void display() {
        if (head == NULL) {
            cout << "No tickets" << endl;
            return;
        }
        Ticket* temp = head;
        while (temp != NULL) {
            cout << "PNR " << temp->pnr << " | " << temp->passengerName
                 << " | Train " << temp->trainId << " | " << temp->source
                 << " to " << temp->destination << " | Rs " << temp->fare
                 << " | " << temp->travelClass << " | Seat " << seatText(temp->seat) << " | " << temp->status << endl;
            temp = temp->next;
        }
    }

    // copy the tickets into an array so they can be sorted
    // owner "" means all tickets, returns how many were copied
    int toArray(Ticket* arr[], int maxSize, string owner) {
        int n = 0;
        Ticket* temp = head;
        while (temp != NULL && n < maxSize) {
            if (owner == "" || temp->owner == owner) {
                arr[n] = temp;
                n++;
            }
            temp = temp->next;
        }
        return n;
    }

    // print only the tickets booked by one passenger
    void displayByOwner(string owner) {
        bool found = false;
        Ticket* temp = head;
        while (temp != NULL) {
            if (temp->owner == owner) {
                cout << "PNR " << temp->pnr << " | " << temp->passengerName
                     << " | Train " << temp->trainId << " | " << temp->source
                     << " to " << temp->destination << " | Rs " << temp->fare
                     << " | " << temp->travelClass << " | Seat " << seatText(temp->seat) << " | " << temp->status << endl;
                found = true;
            }
            temp = temp->next;
        }
        if (found == false) {
            cout << "You have no tickets" << endl;
        }
    }

    // count how many tickets a passenger has
    int countByOwner(string owner) {
        int total = 0;
        Ticket* temp = head;
        while (temp != NULL) {
            if (temp->owner == owner) {
                total++;
            }
            temp = temp->next;
        }
        return total;
    }

    // count how many tickets a train has
    int countByTrain(int trainId) {
        int total = 0;
        Ticket* temp = head;
        while (temp != NULL) {
            if (temp->trainId == trainId) {
                total++;
            }
            temp = temp->next;
        }
        return total;
    }

    // count the confirmed tickets of a train (each one holds a seat)
    int countConfirmedByTrain(int trainId) {
        int total = 0;
        Ticket* temp = head;
        while (temp != NULL) {
            if (temp->trainId == trainId && temp->status == "CONFIRMED") {
                total++;
            }
            temp = temp->next;
        }
        return total;
    }

    // find a ticket by PNR, returns NULL if not found
    // uses the hash map, so no need to walk through the whole list
    Ticket* findByPnr(int pnr) {
        return hashSearch(pnr);
    }

    // remove a ticket by PNR, returns true if it was removed
    bool removeByPnr(int pnr) {
        if (head == NULL) {
            return false;
        }
        // quick check with the hash map, then remove it from the hash map too
        if (hashSearch(pnr) == NULL) {
            return false;
        }
        hashRemove(pnr);

        // case 1: the ticket is the first one
        if (head->pnr == pnr) {
            Ticket* toDelete = head;
            head = head->next;
            delete toDelete;
            return true;
        }
        // case 2: the ticket is somewhere after the first
        Ticket* prev = head;
        Ticket* cur = head->next;
        while (cur != NULL) {
            if (cur->pnr == pnr) {
                prev->next = cur->next;
                delete cur;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }
};

// one node in the waiting queue
class QueueNode {
public:
    int pnr;
    QueueNode* next;
};

// FIFO queue for the waiting list of each train
// passengers who cant get a seat join the back of the queue
// when a seat opens up, the passenger at the front gets it
class WaitingQueue {
public:
    QueueNode* front;
    QueueNode* rear;
    int size;

    WaitingQueue() {
        front = NULL;
        rear = NULL;
        size = 0;
    }

    bool isEmpty() {
        return front == NULL;
    }

    // add a passenger's PNR to the back of the queue
    void enqueue(int pnr) {
        QueueNode* newNode = new QueueNode;
        newNode->pnr = pnr;
        newNode->next = NULL;

        if (rear == NULL) {
            front = rear = newNode;
        } else {
            rear->next = newNode;
            rear = newNode;
        }
        size++;
    }

    // remove and return the PNR at the front of the queue
    int dequeue() {
        if (isEmpty()) {
            return -1;
        }
        QueueNode* temp = front;
        int pnr = temp->pnr;
        front = front->next;
        if (front == NULL) {
            rear = NULL;
        }
        delete temp;
        size--;
        return pnr;
    }

    // see the front PNR without removing it
    int peek() {
        if (isEmpty()) {
            return -1;
        }
        return front->pnr;
    }

    // print all PNRs in the queue from front to back
    void display() {
        if (isEmpty()) {
            cout << "  (empty)" << endl;
            return;
        }
        QueueNode* temp = front;
        int pos = 1;
        while (temp != NULL) {
            cout << "  " << pos << ". PNR " << temp->pnr << endl;
            temp = temp->next;
            pos++;
        }
    }

    // remove a specific PNR from anywhere in the queue
    // needed when a waiting passenger cancels their ticket
    bool remove(int pnr) {
        if (isEmpty()) return false;

        if (front->pnr == pnr) {
            dequeue();
            return true;
        }

        QueueNode* prev = front;
        QueueNode* cur = front->next;
        while (cur != NULL) {
            if (cur->pnr == pnr) {
                prev->next = cur->next;
                if (cur == rear) {
                    rear = prev;
                }
                delete cur;
                size--;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }
};

// one node in the undo stack
class StackNode {
public:
    int pnr;
    StackNode* next;
};

// LIFO stack for undo history
// every booking pushes onto the stack, undo pops the most recent one
class UndoStack {
public:
    StackNode* top;
    int size;

    UndoStack() {
        top = NULL;
        size = 0;
    }

    bool isEmpty() {
        return top == NULL;
    }

    // push a PNR onto the top of the stack
    void push(int pnr) {
        StackNode* newNode = new StackNode;
        newNode->pnr = pnr;
        newNode->next = top;
        top = newNode;
        size++;
    }

    // remove and return the PNR at the top of the stack
    int pop() {
        if (isEmpty()) {
            return -1;
        }
        StackNode* temp = top;
        int pnr = temp->pnr;
        top = top->next;
        delete temp;
        size--;
        return pnr;
    }

    // see the top PNR without removing it
    int peek() {
        if (isEmpty()) {
            return -1;
        }
        return top->pnr;
    }

    // remove a specific PNR from anywhere in the stack
    // needed when a ticket is cancelled manually (not via undo)
    bool remove(int pnr) {
        if (isEmpty()) return false;

        if (top->pnr == pnr) {
            pop();
            return true;
        }

        StackNode* prev = top;
        StackNode* cur = top->next;
        while (cur != NULL) {
            if (cur->pnr == pnr) {
                prev->next = cur->next;
                delete cur;
                size--;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }

    // print all PNRs from top to bottom
    void display() {
        if (isEmpty()) {
            cout << "  (empty)" << endl;
            return;
        }
        cout << "  Top -> ";
        StackNode* temp = top;
        while (temp != NULL) {
            cout << "PNR " << temp->pnr;
            if (temp->next != NULL) cout << " -> ";
            temp = temp->next;
        }
        cout << endl;
    }
};

// one node of the passenger tree
class PassengerNode {
public:
    string username;
    string name;
    PassengerNode* left;
    PassengerNode* right;
};

// binary search tree of passengers, sorted by username
// smaller usernames go to the left, bigger ones to the right
class PassengerTree {
public:
    PassengerNode* root;

    PassengerTree() {
        root = NULL;
    }

    // recursive insert, returns the root of this part of the tree
    PassengerNode* insertNode(PassengerNode* node, string username, string name) {
        if (node == NULL) {
            PassengerNode* newNode = new PassengerNode;
            newNode->username = username;
            newNode->name = name;
            newNode->left = NULL;
            newNode->right = NULL;
            return newNode;
        }
        if (username < node->username) {
            node->left = insertNode(node->left, username, name);
        } else if (username > node->username) {
            node->right = insertNode(node->right, username, name);
        }
        return node;
    }

    void insert(string username, string name) {
        root = insertNode(root, username, name);
    }

    // recursive search, steps counts how many nodes were checked
    PassengerNode* searchNode(PassengerNode* node, string username, int &steps) {
        if (node == NULL) {
            return NULL;
        }
        steps++;
        if (username == node->username) {
            return node;
        }
        if (username < node->username) {
            return searchNode(node->left, username, steps);
        }
        return searchNode(node->right, username, steps);
    }

    PassengerNode* search(string username, int &steps) {
        steps = 0;
        return searchNode(root, username, steps);
    }

    // the smallest node in a tree is the one furthest to the left
    PassengerNode* minNode(PassengerNode* node) {
        while (node->left != NULL) {
            node = node->left;
        }
        return node;
    }

    // recursive delete, returns the root of this part of the tree
    PassengerNode* deleteNode(PassengerNode* node, string username) {
        if (node == NULL) {
            return NULL;
        }
        if (username < node->username) {
            node->left = deleteNode(node->left, username);
        } else if (username > node->username) {
            node->right = deleteNode(node->right, username);
        } else {
            // found the node to delete
            if (node->left == NULL) {
                PassengerNode* rightPart = node->right;
                delete node;
                return rightPart;
            }
            if (node->right == NULL) {
                PassengerNode* leftPart = node->left;
                delete node;
                return leftPart;
            }
            // two children: copy the smallest node of the right side here, then delete that one
            PassengerNode* smallest = minNode(node->right);
            node->username = smallest->username;
            node->name = smallest->name;
            node->right = deleteNode(node->right, node->username);
        }
        return node;
    }

    void remove(string username) {
        root = deleteNode(root, username);
    }

    // inorder: left, node, right (gives sorted order)
    void inorderNode(PassengerNode* node) {
        if (node == NULL) {
            return;
        }
        inorderNode(node->left);
        cout << "  " << node->name << " | username: " << node->username << endl;
        inorderNode(node->right);
    }

    void inorder() {
        inorderNode(root);
    }

    // the three traversals below only print the usernames
    void inorderNames(PassengerNode* node) {
        if (node == NULL) return;
        inorderNames(node->left);
        cout << node->username << " ";
        inorderNames(node->right);
    }

    // preorder: node, left, right
    void preorderNames(PassengerNode* node) {
        if (node == NULL) return;
        cout << node->username << " ";
        preorderNames(node->left);
        preorderNames(node->right);
    }

    // postorder: left, right, node
    void postorderNames(PassengerNode* node) {
        if (node == NULL) return;
        postorderNames(node->left);
        postorderNames(node->right);
        cout << node->username << " ";
    }

    // height = number of levels in the tree
    int height(PassengerNode* node) {
        if (node == NULL) {
            return 0;
        }
        int leftHeight = height(node->left);
        int rightHeight = height(node->right);
        if (leftHeight > rightHeight) {
            return leftHeight + 1;
        }
        return rightHeight + 1;
    }

    int countNodes(PassengerNode* node) {
        if (node == NULL) {
            return 0;
        }
        return 1 + countNodes(node->left) + countNodes(node->right);
    }

    void showTraversals() {
        if (root == NULL) {
            cout << "No passengers registered" << endl;
            return;
        }
        cout << "Inorder   (sorted):  ";
        inorderNames(root);
        cout << endl;
        cout << "Preorder:            ";
        preorderNames(root);
        cout << endl;
        cout << "Postorder:           ";
        postorderNames(root);
        cout << endl;
        cout << "Tree height: " << height(root) << ", passengers: " << countNodes(root) << endl;
    }
};

// ---------- users: closed hashing with double hashing ----------
// every user has its own slot in one array. If the slot is taken, the second hash function
// gives the step size, so the next slots to try are: h1, h1 + h2, h1 + 2*h2, ...
const int USER_TABLE_SIZE = 211;    // a prime number, so the steps visit every slot
const int MAX_USERS = 150;          // the table is never filled more than about 70%

const int SLOT_EMPTY = 0;
const int SLOT_USED = 1;
const int SLOT_DELETED = 2;         // a removed user leaves a "deleted" mark, so searches keep going past it

class User {
public:
    string name;
    string username;
    string password;      // saved as a hash number, never as the real password
    string role;          // PASSENGER or ADMIN
};

class UserSlot {
public:
    User user;
    int state;
};

class UserMap {
public:
    UserSlot table[USER_TABLE_SIZE];
    PassengerTree tree;   // passengers sorted by username (BST), kept in sync with the hash table
    int used;             // how many slots are in use

    UserMap() {
        used = 0;
        for (int i = 0; i < USER_TABLE_SIZE; i++) {
            table[i].state = SLOT_EMPTY;
        }
    }

    // first hash function: add up the character codes
    int hash1(string username) {
        int sum = 0;
        for (int i = 0; i < (int)username.size(); i++) {
            sum = sum + (unsigned char)username[i];
        }
        return sum % USER_TABLE_SIZE;
    }

    // second hash function: gives the step size (never 0)
    int hash2(string username) {
        int sum = 0;
        for (int i = 0; i < (int)username.size(); i++) {
            sum = sum + (unsigned char)username[i] * (i + 1);
        }
        return 1 + sum % (USER_TABLE_SIZE - 2);
    }

    bool isFull() {
        return used >= MAX_USERS;
    }

    // find the slot number of a username, returns -1 if there is no such user
    int findSlot(string username) {
        int start = hash1(username);
        int step = hash2(username);
        for (int i = 0; i < USER_TABLE_SIZE; i++) {
            int slot = (start + i * step) % USER_TABLE_SIZE;
            if (table[slot].state == SLOT_EMPTY) {
                return -1;
            }
            if (table[slot].state == SLOT_USED && table[slot].user.username == username) {
                return slot;
            }
        }
        return -1;
    }

    // find a user by username, returns NULL if there is no such user
    User* search(string username) {
        int slot = findSlot(username);
        if (slot == -1) {
            return NULL;
        }
        return &(table[slot].user);
    }

    // add a user, returns false if the username is taken or the table is full
    bool insert(User u) {
        if (findSlot(u.username) != -1 || isFull()) {
            return false;
        }
        int start = hash1(u.username);
        int step = hash2(u.username);
        for (int i = 0; i < USER_TABLE_SIZE; i++) {
            int slot = (start + i * step) % USER_TABLE_SIZE;
            // an empty slot or a deleted slot can be used
            if (table[slot].state != SLOT_USED) {
                table[slot].user = u;
                table[slot].state = SLOT_USED;
                used++;
                if (u.role == "PASSENGER") {
                    tree.insert(u.username, u.name);
                }
                return true;
            }
        }
        return false;
    }

    // remove a user by username, returns true if it was removed
    bool remove(string username) {
        int slot = findSlot(username);
        if (slot == -1) {
            return false;
        }
        table[slot].state = SLOT_DELETED;
        used--;
        tree.remove(username);
        return true;
    }

    // print all passengers sorted by username (inorder traversal of the tree)
    void displayPassengers() {
        if (tree.root == NULL) {
            cout << "No passengers registered" << endl;
            return;
        }
        tree.inorder();
    }
};

// ---------- stations graph ----------
const int MAX_STATIONS = 20;
const int RATE_PER_KM = 3;       // fare in Rs for every km
const int BIG_DIST = 1000000;         // a very big distance, "no route found yet"
const int STATION_TABLE_SIZE = 41;    // prime number, more than twice the 20 stations (needed for quadratic probing)

// the railway network: stations are nodes, tracks are edges with a distance in km
// stored as an adjacency matrix (2D array)
class StationGraph {
public:
    string names[MAX_STATIONS];
    int graph[MAX_STATIONS][MAX_STATIONS];   // km between two stations, 0 means no direct track
    int count;                               // how many stations there are
    int stationSlot[STATION_TABLE_SIZE];     // closed hashing (quadratic probing): station number in each slot, -1 = empty

    StationGraph() {
        count = 0;
        for (int i = 0; i < STATION_TABLE_SIZE; i++) {
            stationSlot[i] = -1;
        }
        for (int i = 0; i < MAX_STATIONS; i++) {
            for (int j = 0; j < MAX_STATIONS; j++) {
                graph[i][j] = 0;
            }
        }
    }

    // hash function for a station name: add up the character codes
    int stationHash(string name) {
        int sum = 0;
        for (int i = 0; i < (int)name.size(); i++) {
            sum = sum + (unsigned char)name[i];
        }
        return sum % STATION_TABLE_SIZE;
    }

    // put a station number into the hash table, quadratic probing: h, h+1, h+4, h+9, ...
    void insertSlot(int stationNumber) {
        int start = stationHash(names[stationNumber]);
        for (int i = 0; i < STATION_TABLE_SIZE; i++) {
            int slot = (start + i * i) % STATION_TABLE_SIZE;
            if (stationSlot[slot] == -1) {
                stationSlot[slot] = stationNumber;
                return;
            }
        }
    }

    // build the hash table again from the names (needed after a station is removed,
    // because the stations after it get new numbers)
    void rebuildIndex() {
        for (int i = 0; i < STATION_TABLE_SIZE; i++) {
            stationSlot[i] = -1;
        }
        for (int i = 0; i < count; i++) {
            insertSlot(i);
        }
    }

    // find the number of a station from its name, returns -1 if not found
    int findStation(string name) {
        int start = stationHash(name);
        for (int i = 0; i < STATION_TABLE_SIZE; i++) {
            int slot = (start + i * i) % STATION_TABLE_SIZE;
            if (stationSlot[slot] == -1) {
                return -1;
            }
            if (names[stationSlot[slot]] == name) {
                return stationSlot[slot];
            }
        }
        return -1;
    }

    // add a station, returns its number (or -1 if the graph is full)
    int addStation(string name) {
        int pos = findStation(name);
        if (pos != -1) {
            return pos;
        }
        if (count == MAX_STATIONS) {
            return -1;
        }
        names[count] = name;
        count++;
        insertSlot(count - 1);
        return count - 1;
    }

    // add a track between two stations (works in both directions)
    void addTrack(int a, int b, int km) {
        graph[a][b] = km;
        graph[b][a] = km;
    }

    // remove a station by its number, the stations and the matrix after it move up one place
    void removeStation(int index) {
        for (int i = index; i < count - 1; i++) {
            names[i] = names[i + 1];
        }
        // move the rows up
        for (int i = index; i < count - 1; i++) {
            for (int j = 0; j < count; j++) {
                graph[i][j] = graph[i + 1][j];
            }
        }
        // move the columns left
        for (int j = index; j < count - 1; j++) {
            for (int i = 0; i < count; i++) {
                graph[i][j] = graph[i][j + 1];
            }
        }
        // clear the last row and column, they are not used anymore
        count--;
        for (int i = 0; i <= count; i++) {
            graph[count][i] = 0;
            graph[i][count] = 0;
        }
        rebuildIndex();
    }

    // print every station with the stations it is directly connected to
    void display() {
        for (int i = 0; i < count; i++) {
            cout << names[i] << ": ";
            bool first = true;
            for (int j = 0; j < count; j++) {
                if (graph[i][j] != 0) {
                    if (first == false) cout << ", ";
                    cout << names[j] << " (" << graph[i][j] << " km)";
                    first = false;
                }
            }
            if (first == true) cout << "no tracks";
            cout << endl;
        }
    }

    // print the route by going back through previous[] (recursion)
    void printPath(int previous[], int node) {
        if (previous[node] != -1) {
            printPath(previous, previous[node]);
            cout << " -> ";
        }
        cout << names[node];
    }

    // add up the km of the route (recursion)
    int pathDistance(int previous[], int node) {
        if (previous[node] == -1) {
            return 0;
        }
        return graph[previous[node]][node] + pathDistance(previous, previous[node]);
    }

    // count the tracks used by the route (recursion)
    int pathTracks(int previous[], int node) {
        if (previous[node] == -1) {
            return 0;
        }
        return 1 + pathTracks(previous, previous[node]);
    }

    // BFS: finds the route with the fewest tracks
    // returns the distance of that route in km, or -1 if there is no route
    int bfs(int start, int target, int previous[]) {
        bool visited[MAX_STATIONS];
        int queue[MAX_STATIONS];     // queue made with an array
        int front = 0;
        int rear = 0;

        for (int i = 0; i < count; i++) {
            visited[i] = false;
            previous[i] = -1;
        }

        visited[start] = true;
        queue[rear++] = start;

        while (front < rear) {
            int current = queue[front++];
            if (current == target) {
                break;
            }
            for (int next = 0; next < count; next++) {
                if (graph[current][next] != 0 && visited[next] == false) {
                    visited[next] = true;
                    previous[next] = current;
                    queue[rear++] = next;
                }
            }
        }

        if (visited[target] == false) {
            return -1;
        }
        return pathDistance(previous, target);
    }

    // DFS helper (recursion): goes along every possible route from "current" to the target
    // without visiting a station twice. path[] is the route being tried right now,
    // bestPath[] keeps the shortest complete route found so far.
    void dfsVisit(int current, int target, bool visited[], int path[], int pathLength, int distance,
                  int &bestDistance, int bestPath[], int &bestLength) {
        visited[current] = true;
        path[pathLength] = current;
        pathLength++;

        if (current == target) {
            // reached the target: keep this route if it is shorter than the best one so far
            if (distance < bestDistance) {
                bestDistance = distance;
                bestLength = pathLength;
                for (int i = 0; i < pathLength; i++) {
                    bestPath[i] = path[i];
                }
            }
        } else {
            for (int next = 0; next < count; next++) {
                // skip routes that are already longer than the best one (no need to continue them)
                if (graph[current][next] != 0 && visited[next] == false
                    && distance + graph[current][next] < bestDistance) {
                    dfsVisit(next, target, visited, path, pathLength, distance + graph[current][next],
                             bestDistance, bestPath, bestLength);
                }
            }
        }

        visited[current] = false;    // backtrack: this station can be used by other routes
    }

    // finds the route with the shortest distance in km using DFS
    // returns the distance, or -1 if there is no route. previous[] is filled like in BFS.
    int dfsShortest(int start, int target, int previous[]) {
        bool visited[MAX_STATIONS];
        int path[MAX_STATIONS];
        int bestPath[MAX_STATIONS];
        int bestDistance = BIG_DIST;
        int bestLength = 0;

        for (int i = 0; i < count; i++) {
            visited[i] = false;
            previous[i] = -1;
        }

        dfsVisit(start, target, visited, path, 0, 0, bestDistance, bestPath, bestLength);

        if (bestLength == 0) {
            return -1;
        }
        // fill previous[] from the best route, so the same printing functions work
        for (int i = 1; i < bestLength; i++) {
            previous[bestPath[i]] = bestPath[i - 1];
        }
        return bestDistance;
    }
};

// ---------- doubly linked list: the stations on a train's route ----------
class RouteNode {
public:
    string station;
    int km;            // distance from the first station
    RouteNode* next;
    RouteNode* prev;
};

class RouteList {
public:
    RouteNode* head;
    RouteNode* tail;

    RouteList() {
        head = NULL;
        tail = NULL;
    }

    // add a station at the end of the route
    void addStation(string station, int km) {
        RouteNode* newNode = new RouteNode;
        newNode->station = station;
        newNode->km = km;
        newNode->next = NULL;
        newNode->prev = tail;
        if (head == NULL) {
            head = newNode;
        } else {
            tail->next = newNode;
        }
        tail = newNode;
    }

    // print the route from the first station to the last (using next)
    void showForward() {
        RouteNode* temp = head;
        while (temp != NULL) {
            cout << temp->station << " (" << temp->km << " km)";
            if (temp->next != NULL) cout << " -> ";
            temp = temp->next;
        }
        cout << endl;
    }

    // print the route from the last station back to the first (using prev)
    void showBackward() {
        RouteNode* temp = tail;
        while (temp != NULL) {
            cout << temp->station << " (" << temp->km << " km)";
            if (temp->prev != NULL) cout << " -> ";
            temp = temp->prev;
        }
        cout << endl;
    }

    // delete all the nodes
    void clear() {
        RouteNode* temp = head;
        while (temp != NULL) {
            RouteNode* toDelete = temp;
            temp = temp->next;
            delete toDelete;
        }
        head = NULL;
        tail = NULL;
    }
};

// ---------- circular linked list: departures that repeat every day ----------
class DepartureNode {
public:
    int trainId;
    string name;
    int departure;       // HHMM
    DepartureNode* next;
};

// after the last departure of the day the list goes back to the first one
class DepartureCircle {
public:
    DepartureNode* head;
    int size;

    DepartureCircle() {
        head = NULL;
        size = 0;
    }

    // insert a departure and keep the circle sorted by time
    void insertSorted(int trainId, string name, int departure) {
        DepartureNode* newNode = new DepartureNode;
        newNode->trainId = trainId;
        newNode->name = name;
        newNode->departure = departure;
        size++;

        if (head == NULL) {
            head = newNode;
            newNode->next = newNode;      // points to itself
            return;
        }
        // earlier than the first one: becomes the new head
        if (departure < head->departure) {
            DepartureNode* last = head;
            while (last->next != head) {
                last = last->next;
            }
            newNode->next = head;
            last->next = newNode;
            head = newNode;
            return;
        }
        // otherwise go forward until the next one is later (or we are back at the head)
        DepartureNode* temp = head;
        while (temp->next != head && temp->next->departure <= departure) {
            temp = temp->next;
        }
        newNode->next = temp->next;
        temp->next = newNode;
    }

    // delete all the nodes
    void clear() {
        if (head == NULL) {
            return;
        }
        DepartureNode* temp = head->next;
        while (temp != head) {
            DepartureNode* toDelete = temp;
            temp = temp->next;
            delete toDelete;
        }
        delete head;
        head = NULL;
        size = 0;
    }
};

// ---------- stack made with an array: recent route searches ----------
const int HISTORY_SIZE = 5;

class SearchStack {
public:
    string items[HISTORY_SIZE];
    int top;                      // index of the top item, -1 when empty

    SearchStack() {
        top = -1;
    }

    bool isEmpty() {
        return top == -1;
    }

    bool isFull() {
        return top == HISTORY_SIZE - 1;
    }

    // push a search on top, if the stack is full the oldest one is dropped
    void push(string item) {
        if (isFull()) {
            for (int i = 1; i < HISTORY_SIZE; i++) {
                items[i - 1] = items[i];
            }
            top--;
        }
        top++;
        items[top] = item;
    }

    // remove and return the top item
    string pop() {
        string item = items[top];
        top--;
        return item;
    }

    // print from the newest search to the oldest
    void display() {
        if (isEmpty()) {
            cout << "  (no searches yet)" << endl;
            return;
        }
        for (int i = top; i >= 0; i--) {
            cout << "  " << items[i] << endl;
        }
    }
};

// ---------- queue made with an array: messages waiting for a passenger ----------
const int QUEUE_SIZE = 20;

class Notification {
public:
    string username;
    string message;
};

// circular array queue: front and rear wrap around to the start of the array
class NotificationQueue {
public:
    Notification items[QUEUE_SIZE];
    int front;
    int rear;
    int size;

    NotificationQueue() {
        front = 0;
        rear = 0;
        size = 0;
    }

    bool isEmpty() {
        return size == 0;
    }

    bool isFull() {
        return size == QUEUE_SIZE;
    }

    // add a message at the back, returns false if the queue is full
    bool enqueue(string username, string message) {
        if (isFull()) {
            return false;
        }
        items[rear].username = username;
        items[rear].message = message;
        rear = (rear + 1) % QUEUE_SIZE;
        size++;
        return true;
    }

    // remove and return the message at the front
    Notification dequeue() {
        Notification n = items[front];
        front = (front + 1) % QUEUE_SIZE;
        size--;
        return n;
    }

    // show and remove the messages of one passenger, the others go back in the same order
    void deliver(string username) {
        int total = size;
        bool shownHeader = false;
        for (int i = 0; i < total; i++) {
            Notification n = dequeue();
            if (n.username == username) {
                if (shownHeader == false) {
                    cout << "--- You have new messages ---" << endl;
                    shownHeader = true;
                }
                cout << "  * " << n.message << endl;
            } else {
                enqueue(n.username, n.message);
            }
        }
    }
};

// one queue for the whole program
NotificationQueue notifications;

// show the waiting list for every train
// the queues are indexed by train id, so sorting the trains does not mix them up
void showWaitingLists(Train trains[], int trainCount, WaitingQueue waitQueues[]) {
    cout << "\n--- Waiting Lists ---" << endl;
    for (int i = 0; i < trainCount; i++) {
        cout << trains[i].name << " (ID " << trains[i].id << "):" << endl;
        waitQueues[trains[i].id].display();
    }
}

// mark the seats that are taken on a train (2D array): true = booked
void buildSeatGrid(TicketList &list, int trainId, bool taken[SEAT_ROWS][SEAT_COLS]) {
    for (int r = 0; r < SEAT_ROWS; r++) {
        for (int c = 0; c < SEAT_COLS; c++) {
            taken[r][c] = false;
        }
    }
    Ticket* temp = list.head;
    while (temp != NULL) {
        if (temp->trainId == trainId && temp->status == "CONFIRMED" && temp->seat >= 0) {
            taken[temp->seat / SEAT_COLS][temp->seat % SEAT_COLS] = true;
        }
        temp = temp->next;
    }
}

// print the seat map of a train
void showSeatMap(string trainName, int capacity, bool taken[SEAT_ROWS][SEAT_COLS]) {
    cout << "Seat map for " << trainName << " ([X] = booked, [ ] = free)" << endl;
    cout << "      A    B    C    D" << endl;
    int rows = (capacity + SEAT_COLS - 1) / SEAT_COLS;
    for (int r = 0; r < rows; r++) {
        cout << "  " << r + 1;
        if (r + 1 < 10) cout << " ";
        cout << " ";
        for (int c = 0; c < SEAT_COLS; c++) {
            int seat = r * SEAT_COLS + c;
            if (seat >= capacity) {
                cout << "     ";
            } else if (taken[r][c]) {
                cout << "[X]  ";
            } else {
                cout << "[ ]  ";
            }
        }
        cout << endl;
    }
}

// turn text like 2B into a seat number, returns -1 if it is not a valid seat
int seatFromText(string text, int capacity) {
    if (text.size() < 2) {
        return -1;
    }
    char letter = text[text.size() - 1];
    if (letter >= 'a' && letter <= 'z') {
        letter = letter - 'a' + 'A';
    }
    int row = 0;
    for (int i = 0; i < (int)text.size() - 1; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return -1;
        }
        row = row * 10 + (text[i] - '0');
    }
    if (row < 1 || letter < 'A' || letter >= 'A' + SEAT_COLS) {
        return -1;
    }
    int seat = (row - 1) * SEAT_COLS + (letter - 'A');
    if (seat >= capacity) {
        return -1;
    }
    return seat;
}

// show the seat map and let the passenger pick a free seat, returns -1 if the passenger cancels
int chooseSeat(TicketList &list, int trainId, string trainName, int capacity) {
    bool taken[SEAT_ROWS][SEAT_COLS];
    string text;
    while (true) {
        buildSeatGrid(list, trainId, taken);
        showSeatMap(trainName, capacity, taken);
        cout << "Choose a seat (for example 2B), 0 for the first free seat, q to cancel: ";
        cin >> text;

        if (text == "q" || text == "Q") {
            return -1;
        }
        if (text == "0") {
            for (int s = 0; s < capacity; s++) {
                if (taken[s / SEAT_COLS][s % SEAT_COLS] == false) {
                    return s;
                }
            }
        }
        int seat = seatFromText(text, capacity);
        if (seat == -1) {
            cout << "Invalid seat, try again" << endl;
        } else if (taken[seat / SEAT_COLS][seat % SEAT_COLS]) {
            cout << "That seat is already booked, choose another" << endl;
        } else {
            return seat;
        }
    }
}

// show the seat map of any train
void viewSeatMap(Train trains[], int trainCount, TicketList &list) {
    int id;
    cout << "Enter train id: ";
    id = readNumber();
    int pos = linearSearch(trains, trainCount, id);
    if (pos == -1) {
        cout << "Train not found" << endl;
        return;
    }
    bool taken[SEAT_ROWS][SEAT_COLS];
    buildSeatGrid(list, id, taken);
    int capacity = trains[pos].seats + list.countConfirmedByTrain(id);
    showSeatMap(trains[pos].name, capacity, taken);
}

// book a ticket for the logged in passenger
// the & means the original list and counter are changed, not copies
void bookTicket(Train trains[], int trainCount, TicketList &list, int &nextPnr, WaitingQueue waitQueues[], UndoStack &undoStack, User* me) {
    int id;
    cout << "Enter train id: ";
    id = readNumber();

    int pos = linearSearch(trains, trainCount, id);
    if (pos == -1) {
        cout << "Train not found" << endl;
        return;
    }

    // choose the class, business costs 50% more
    int baseFare = trains[pos].fare;
    int classChoice;
    cout << "1. Economy (Rs " << baseFare << ")" << endl;
    cout << "2. Business (Rs " << baseFare * 3 / 2 << ")" << endl;
    cout << "Choose class: ";
    classChoice = readNumber();
    string travelClass = "ECONOMY";
    int fare = baseFare;
    if (classChoice == 2) {
        travelClass = "BUSINESS";
        fare = baseFare * 3 / 2;
    } else if (classChoice != 1) {
        cout << "Invalid choice" << endl;
        return;
    }

    string status;
    int seat = -1;
    if (trains[pos].seats > 0) {
        // seats left + confirmed tickets = total seats of the train
        int capacity = trains[pos].seats + list.countConfirmedByTrain(id);
        seat = chooseSeat(list, id, trains[pos].name, capacity);
        if (seat == -1) {
            cout << "Booking cancelled" << endl;
            return;
        }
        trains[pos].seats--;
        status = "CONFIRMED";
    } else {
        status = "WAITING";
    }

    list.addTicket(nextPnr, me->name, id, trains[pos].source, trains[pos].destination, fare, status, me->username, seat, travelClass);

    if (status == "WAITING") {
        waitQueues[id].enqueue(nextPnr);
        cout << "Train is full. You have been added to the waiting list." << endl;
        cout << "Your position in queue: " << waitQueues[id].size << endl;
    }

    undoStack.push(nextPnr);
    cout << "Ticket booked. Your PNR is " << nextPnr << " (" << status << ")" << endl;
    if (seat != -1) {
        cout << "Your seat: " << seatText(seat) << " (" << travelClass << ", Rs " << fare << ")" << endl;
    }
    nextPnr++;
}

// cancel a ticket using its PNR
// requiredOwner is the passenger's username, the admin passes "" and can cancel any ticket
void cancelTicket(Train trains[], int trainCount, TicketList &list, WaitingQueue waitQueues[], UndoStack &undoStack, string requiredOwner) {
    int pnr;
    cout << "Enter PNR: ";
    pnr = readNumber();

    Ticket* t = list.findByPnr(pnr);
    if (t == NULL) {
        cout << "Ticket not found" << endl;
        return;
    }

    // a passenger can only cancel his own tickets
    if (requiredOwner != "" && t->owner != requiredOwner) {
        cout << "This ticket does not belong to you" << endl;
        return;
    }

    if (t->status == "CONFIRMED") {
        int pos = linearSearch(trains, trainCount, t->trainId);

        // check if someone is waiting in the queue for this train
        if (!waitQueues[t->trainId].isEmpty()) {
            // promote the front of the waiting list to confirmed
            int promotedPnr = waitQueues[t->trainId].dequeue();
            Ticket* promoted = list.findByPnr(promotedPnr);
            if (promoted != NULL) {
                promoted->status = "CONFIRMED";
                promoted->seat = t->seat;      // the promoted passenger gets the seat that was freed
                cout << "PNR " << promotedPnr << " has been promoted from waiting list to CONFIRMED" << endl;
                notifications.enqueue(promoted->owner, "Your ticket PNR " + to_string(promotedPnr) + " moved from the waiting list to CONFIRMED, seat " + seatText(promoted->seat));
            }
        } else {
            // no one waiting, seat goes back to the train
            trains[pos].seats++;
        }
    } else if (t->status == "WAITING") {
        // remove from the waiting queue
        waitQueues[t->trainId].remove(pnr);
    }

    undoStack.remove(pnr);
    list.removeByPnr(pnr);
    cout << "Ticket " << pnr << " cancelled" << endl;
}

// undo the most recent booking using the stack
void undoLastBooking(Train trains[], int trainCount, TicketList &list, WaitingQueue waitQueues[], UndoStack &undoStack) {
    if (undoStack.isEmpty()) {
        cout << "Nothing to undo" << endl;
        return;
    }

    int pnr = undoStack.pop();
    Ticket* t = list.findByPnr(pnr);
    if (t == NULL) {
        cout << "Ticket already removed" << endl;
        return;
    }

    cout << "Undoing booking: PNR " << pnr << " (" << t->passengerName << ")" << endl;

    if (t->status == "CONFIRMED") {
        int pos = linearSearch(trains, trainCount, t->trainId);

        if (!waitQueues[t->trainId].isEmpty()) {
            int promotedPnr = waitQueues[t->trainId].dequeue();
            Ticket* promoted = list.findByPnr(promotedPnr);
            if (promoted != NULL) {
                promoted->status = "CONFIRMED";
                promoted->seat = t->seat;      // the promoted passenger gets the seat that was freed
                cout << "PNR " << promotedPnr << " has been promoted from waiting list to CONFIRMED" << endl;
                notifications.enqueue(promoted->owner, "Your ticket PNR " + to_string(promotedPnr) + " moved from the waiting list to CONFIRMED, seat " + seatText(promoted->seat));
            }
        } else {
            trains[pos].seats++;
        }
    } else if (t->status == "WAITING") {
        waitQueues[t->trainId].remove(pnr);
    }

    list.removeByPnr(pnr);
    cout << "Booking undone successfully" << endl;
}

// ---------- file handling ----------
// every record is one line, fields are separated by |

// write all trains into data/trains.txt
void saveTrains(Train trains[], int count) {
    ofstream out("data/trains.txt");
    if (!out) {
        cout << "Could not save trains (is there a data folder?)" << endl;
        return;
    }
    for (int i = 0; i < count; i++) {
        out << trains[i].id << "|" << trains[i].name << "|" << trains[i].source << "|"
            << trains[i].destination << "|" << trains[i].departure << "|"
            << trains[i].fare << "|" << trains[i].seats << endl;
    }
    out.close();
}

// read trains from data/trains.txt, returns how many were loaded (0 if no file)
int loadTrains(Train trains[], int maxTrains) {
    ifstream in("data/trains.txt");
    if (!in) {
        return 0;
    }
    int count = 0;
    string idText, name, source, destination, depText, fareText, seatsText;
    while (count < maxTrains && getline(in, idText, '|')) {
        getline(in, name, '|');
        getline(in, source, '|');
        getline(in, destination, '|');
        getline(in, depText, '|');
        getline(in, fareText, '|');
        getline(in, seatsText);

        trains[count].id = stoi(idText);
        trains[count].name = name;
        trains[count].source = source;
        trains[count].destination = destination;
        trains[count].departure = stoi(depText);
        trains[count].fare = stoi(fareText);
        trains[count].seats = stoi(seatsText);
        count++;
    }
    in.close();
    return count;
}

// write all tickets into data/tickets.txt
void saveTickets(TicketList &list) {
    ofstream out("data/tickets.txt");
    if (!out) {
        cout << "Could not save tickets (is there a data folder?)" << endl;
        return;
    }
    Ticket* temp = list.head;
    while (temp != NULL) {
        out << temp->pnr << "|" << temp->passengerName << "|" << temp->trainId << "|"
            << temp->source << "|" << temp->destination << "|" << temp->fare << "|"
            << temp->status << "|" << temp->owner << "|" << temp->seat << "|" << temp->travelClass << endl;
        temp = temp->next;
    }
    out.close();
}

// read tickets from data/tickets.txt
// waiting tickets are put back into their train's queue, in the same order
void loadTickets(TicketList &list, WaitingQueue waitQueues[], int &nextPnr) {
    ifstream in("data/tickets.txt");
    if (!in) {
        return;
    }
    string pnrText, name, trainIdText, source, destination, fareText, status, owner, seatField, classField;
    while (getline(in, pnrText, '|')) {
        getline(in, name, '|');
        getline(in, trainIdText, '|');
        getline(in, source, '|');
        getline(in, destination, '|');
        getline(in, fareText, '|');
        getline(in, status, '|');
        getline(in, owner, '|');
        getline(in, seatField, '|');
        getline(in, classField);

        int pnr = stoi(pnrText);
        int trainId = stoi(trainIdText);
        int fare = stoi(fareText);

        // old files without a seat or class get the default values
        int seat = -1;
        if (seatField != "") {
            seat = stoi(seatField);
        }
        if (classField == "") {
            classField = "ECONOMY";
        }
        list.addTicket(pnr, name, trainId, source, destination, fare, status, owner, seat, classField);

        if (status == "WAITING") {
            waitQueues[trainId].enqueue(pnr);
        }
        if (pnr >= nextPnr) {
            nextPnr = pnr + 1;
        }
    }
    in.close();
}

// write all passengers into data/users.txt (the admin is built into the program, so not saved)
void saveUsers(UserMap &users) {
    ofstream out("data/users.txt");
    if (!out) {
        cout << "Could not save users (is there a data folder?)" << endl;
        return;
    }
    for (int i = 0; i < USER_TABLE_SIZE; i++) {
        if (users.table[i].state == SLOT_USED && users.table[i].user.role == "PASSENGER") {
            out << users.table[i].user.name << "|" << users.table[i].user.username << "|"
                << users.table[i].user.password << "|" << users.table[i].user.role << endl;
        }
    }
    out.close();
}

// read the passengers from data/users.txt
void loadUsers(UserMap &users) {
    ifstream in("data/users.txt");
    if (!in) {
        return;
    }
    User u;
    while (getline(in, u.name, '|')) {
        getline(in, u.username, '|');
        getline(in, u.password, '|');
        getline(in, u.role);
        users.insert(u);
    }
    in.close();
}

// write the stations and tracks into data/stations.txt and data/tracks.txt
void saveStations(StationGraph &g) {
    ofstream out1("data/stations.txt");
    ofstream out2("data/tracks.txt");
    if (!out1 || !out2) {
        cout << "Could not save stations (is there a data folder?)" << endl;
        return;
    }
    for (int i = 0; i < g.count; i++) {
        out1 << g.names[i] << endl;
    }
    for (int i = 0; i < g.count; i++) {
        for (int j = i + 1; j < g.count; j++) {
            if (g.graph[i][j] != 0) {
                out2 << g.names[i] << "|" << g.names[j] << "|" << g.graph[i][j] << endl;
            }
        }
    }
    out1.close();
    out2.close();
}

// read the stations and tracks from the files
// if there are no files yet, start with the default network and save it
void loadStations(StationGraph &g) {
    ifstream in1("data/stations.txt");
    if (in1) {
        string name;
        while (getline(in1, name)) {
            if (name != "") {
                g.addStation(name);
            }
        }
        in1.close();
    }

    ifstream in2("data/tracks.txt");
    if (in2) {
        string nameA, nameB, kmText;
        while (getline(in2, nameA, '|')) {
            getline(in2, nameB, '|');
            getline(in2, kmText);
            int a = g.findStation(nameA);
            int b = g.findStation(nameB);
            if (a != -1 && b != -1) {
                g.addTrack(a, b, stoi(kmText));
            }
        }
        in2.close();
    }

    if (g.count == 0) {
        g.addStation("Karachi");
        g.addStation("Hyderabad");
        g.addStation("Sukkur");
        g.addStation("Multan");
        g.addStation("Faisalabad");
        g.addStation("Lahore");
        g.addStation("Rawalpindi");
        g.addStation("Peshawar");

        g.addTrack(g.findStation("Karachi"), g.findStation("Hyderabad"), 165);
        g.addTrack(g.findStation("Hyderabad"), g.findStation("Sukkur"), 300);
        g.addTrack(g.findStation("Sukkur"), g.findStation("Multan"), 390);
        g.addTrack(g.findStation("Multan"), g.findStation("Faisalabad"), 240);
        g.addTrack(g.findStation("Multan"), g.findStation("Lahore"), 400);
        g.addTrack(g.findStation("Faisalabad"), g.findStation("Lahore"), 150);
        g.addTrack(g.findStation("Lahore"), g.findStation("Rawalpindi"), 290);
        g.addTrack(g.findStation("Rawalpindi"), g.findStation("Peshawar"), 170);
        saveStations(g);
    }
}

// calculate every train's fare: distance of the shortest route x rate per km
// trains whose stations are not in the graph keep their old fare
void updateFares(Train trains[], int trainCount, StationGraph &railMap) {
    for (int i = 0; i < trainCount; i++) {
        int a = railMap.findStation(trains[i].source);
        int b = railMap.findStation(trains[i].destination);
        if (a != -1 && b != -1) {
            int previous[MAX_STATIONS];
            int km = railMap.dfsShortest(a, b, previous);
            if (km != -1) {
                trains[i].fare = km * RATE_PER_KM;
            }
        }
    }
}

// save everything (called after every booking, cancel and undo)
void saveData(Train trains[], int count, TicketList &list) {
    saveTrains(trains, count);
    saveTickets(list);
}

// password hashing: the password is turned into a number, and only the number is saved
// (hash function: multiply by 33 and add each character, then keep the remainder)
string hashPassword(string password) {
    unsigned long long h = 5381;
    for (int i = 0; i < (int)password.size(); i++) {
        h = (h * 33 + (unsigned char)password[i]) % 1000000007ULL;
    }
    return to_string(h);
}

// check that text does not contain the | character (it is used to separate fields in the files)
bool hasBar(string text) {
    for (int i = 0; i < (int)text.size(); i++) {
        if (text[i] == '|') {
            return true;
        }
    }
    return false;
}

// create a new passenger account
void registerUser(UserMap &users) {
    string name, username, password;
    cout << "Enter your full name: ";
    cin.ignore();
    getline(cin, name);
    cout << "Choose a username: ";
    cin >> username;
    cout << "Choose a password: ";
    cin >> password;

    if (name == "" || hasBar(name) || hasBar(username) || hasBar(password)) {
        cout << "Invalid input. The name cannot be empty and nothing can contain the | character." << endl;
        return;
    }

    if (users.isFull()) {
        cout << "The user limit has been reached, no more accounts can be created" << endl;
        return;
    }

    User u;
    u.name = name;
    u.username = username;
    u.password = hashPassword(password);
    u.role = "PASSENGER";

    if (users.insert(u) == false) {
        cout << "That username is already taken" << endl;
        return;
    }
    saveUsers(users);
    cout << "Account created. You can login now." << endl;
}

// ask for username and password, returns the user or NULL if login failed
User* loginUser(UserMap &users) {
    string username, password;
    cout << "Username: ";
    cin >> username;
    cout << "Password: ";
    cin >> password;

    User* u = users.search(username);
    if (u == NULL || u->password != hashPassword(password)) {
        cout << "Wrong username or password" << endl;
        return NULL;
    }
    cout << "Welcome, " << u->name << " (" << u->role << ")" << endl;
    return u;
}

// print one ticket
void printTicket(Ticket* t) {
    cout << "PNR " << t->pnr << " | " << t->passengerName
         << " | Train " << t->trainId << " | " << t->source
         << " to " << t->destination << " | Rs " << t->fare
         << " | " << t->travelClass << " | Seat " << seatText(t->seat) << " | " << t->status << endl;
}

// merge two sorted parts of arr: left..mid and mid+1..right (sorted by fare)
void mergeParts(Ticket* arr[], Ticket* temp[], int left, int mid, int right) {
    int i = left;
    int j = mid + 1;
    int k = left;
    while (i <= mid && j <= right) {
        if (arr[i]->fare <= arr[j]->fare) {
            temp[k++] = arr[i++];
        } else {
            temp[k++] = arr[j++];
        }
    }
    while (i <= mid) {
        temp[k++] = arr[i++];
    }
    while (j <= right) {
        temp[k++] = arr[j++];
    }
    for (int x = left; x <= right; x++) {
        arr[x] = temp[x];
    }
}

// merge sort (recursion): sort the left half, sort the right half, then merge them
void mergeSort(Ticket* arr[], Ticket* temp[], int left, int right) {
    if (left >= right) {
        return;
    }
    int mid = (left + right) / 2;
    mergeSort(arr, temp, left, mid);
    mergeSort(arr, temp, mid + 1, right);
    mergeParts(arr, temp, left, mid, right);
}

// insertion sort by fare: take each ticket and slide it back into the right place
void insertionSortByFare(Ticket* arr[], int n) {
    for (int i = 1; i < n; i++) {
        Ticket* key = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j]->fare > key->fare) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

// admin: all tickets, lowest fare first (merge sort, because the list can be long)
void showAllTicketsMergeSorted(TicketList &tickets) {
    Ticket* arr[MAX_TICKETS];
    Ticket* temp[MAX_TICKETS];
    int n = tickets.toArray(arr, MAX_TICKETS, "");
    if (n == 0) {
        cout << "No tickets" << endl;
        return;
    }
    mergeSort(arr, temp, 0, n - 1);
    cout << "All tickets sorted by fare (lowest first):" << endl;
    for (int i = 0; i < n; i++) {
        printTicket(arr[i]);
    }
}

// passenger: own tickets, lowest fare first (insertion sort, because the list is short)
void showMyTicketsInsertionSorted(TicketList &tickets, string owner) {
    Ticket* arr[MAX_TICKETS];
    int n = tickets.toArray(arr, MAX_TICKETS, owner);
    if (n == 0) {
        cout << "You have no tickets" << endl;
        return;
    }
    insertionSortByFare(arr, n);
    cout << "Your tickets sorted by fare (lowest first):" << endl;
    for (int i = 0; i < n; i++) {
        printTicket(arr[i]);
    }
}

// find a route between two stations and show the distance and fare estimate
void findRoute(StationGraph &railMap, SearchStack &history) {
    string from, to;
    int type;
    cout << "From: ";
    cin >> from;
    cout << "To: ";
    cin >> to;

    int a = railMap.findStation(from);
    int b = railMap.findStation(to);
    if (a == -1 || b == -1) {
        cout << "Station not found" << endl;
        return;
    }
    if (a == b) {
        cout << "Choose two different stations" << endl;
        return;
    }

    cout << "1. Fewest stops" << endl;
    cout << "2. Shortest distance" << endl;
    cout << "Enter choice: ";
    type = readNumber();

    int previous[MAX_STATIONS];
    int km;
    if (type == 1) {
        km = railMap.bfs(a, b, previous);
    } else if (type == 2) {
        km = railMap.dfsShortest(a, b, previous);
    } else {
        cout << "Invalid choice" << endl;
        return;
    }

    if (km == -1) {
        cout << "No route found" << endl;
        return;
    }
    cout << "Route: ";
    railMap.printPath(previous, b);
    cout << endl;
    cout << "Tracks: " << railMap.pathTracks(previous, b) << endl;
    cout << "Distance: " << km << " km" << endl;
    cout << "Fare estimate: Rs " << km * RATE_PER_KM << endl;

    // remember this search
    string kind = "shortest distance";
    if (type == 1) {
        kind = "fewest stops";
    }
    history.push(from + " to " + to + " (" + kind + ", " + to_string(km) + " km)");
}

// print a time like 915 as 09:15
void showTime(int t) {
    int h = t / 100;
    int m = t % 100;
    if (h < 10) cout << "0";
    cout << h << ":";
    if (m < 10) cout << "0";
    cout << m;
}

// build the route list: the stations before this one first, then this one (recursion)
void buildRoute(RouteList &route, StationGraph &railMap, int previous[], int node) {
    if (previous[node] != -1) {
        buildRoute(route, railMap, previous, previous[node]);
    }
    route.addStation(railMap.names[node], railMap.pathDistance(previous, node));
}

// show the stations of a train and move forward and backward through them
void viewTrainRoute(Train trains[], int trainCount, StationGraph &railMap) {
    int id;
    cout << "Enter train id: ";
    id = readNumber();
    int pos = linearSearch(trains, trainCount, id);
    if (pos == -1) {
        cout << "Train not found" << endl;
        return;
    }
    int a = railMap.findStation(trains[pos].source);
    int b = railMap.findStation(trains[pos].destination);
    if (a == -1 || b == -1) {
        cout << "This train's stations are not on the map" << endl;
        return;
    }
    int previous[MAX_STATIONS];
    if (railMap.dfsShortest(a, b, previous) == -1) {
        cout << "No route found for this train" << endl;
        return;
    }

    RouteList route;
    buildRoute(route, railMap, previous, b);

    cout << trains[pos].name << ": " << trains[pos].source << " to " << trains[pos].destination << endl;
    RouteNode* current = route.head;
    char key = 'x';
    while (key != 'q') {
        cout << "You are at: " << current->station << " (" << current->km << " km from start)" << endl;
        cout << "n = next station, p = previous station, l = list route, b = list backwards, q = quit: ";
        cin >> key;
        if (key == 'n') {
            if (current->next == NULL) {
                cout << "This is the last station" << endl;
            } else {
                current = current->next;
            }
        } else if (key == 'p') {
            if (current->prev == NULL) {
                cout << "This is the first station" << endl;
            } else {
                current = current->prev;
            }
        } else if (key == 'l') {
            route.showForward();
        } else if (key == 'b') {
            route.showBackward();
        } else if (key != 'q') {
            cout << "Invalid key" << endl;
        }
    }
    route.clear();
}

// show the next 3 departures after a given time, it goes around to the next day (circular list)
void showNextDepartures(Train trains[], int trainCount) {
    int time;
    cout << "Enter the time as HHMM (for example 1430): ";
    time = readNumber();
    if (time < 0 || time > 2359 || time % 100 > 59) {
        cout << "Invalid time" << endl;
        return;
    }

    DepartureCircle circle;
    for (int i = 0; i < trainCount; i++) {
        circle.insertSorted(trains[i].id, trains[i].name, trains[i].departure);
    }
    if (circle.head == NULL) {
        cout << "No trains" << endl;
        return;
    }

    // find the first departure at or after this time, if there is none we go around to the head
    DepartureNode* start = circle.head;
    bool nextDay = true;
    DepartureNode* temp = circle.head;
    for (int i = 0; i < circle.size; i++) {
        if (temp->departure >= time) {
            start = temp;
            nextDay = false;
            break;
        }
        temp = temp->next;
    }

    int howMany = 3;
    if (circle.size < howMany) {
        howMany = circle.size;
    }
    cout << "Next departures after ";
    showTime(time);
    cout << ":" << endl;
    DepartureNode* p = start;
    for (int i = 0; i < howMany; i++) {
        cout << "  " << p->name << " (train " << p->trainId << ") at ";
        showTime(p->departure);
        if (nextDay) {
            cout << " (next day)";
        }
        cout << endl;
        // going from the last departure to the first one means a new day starts
        if (p->next->departure < p->departure) {
            nextDay = true;
        }
        p = p->next;
    }
    circle.clear();
}

// find a train by its id: sort a copy of the trains by id, then use binary search
void findTrainById(Train trains[], int trainCount) {
    int id;
    cout << "Enter train id: ";
    id = readNumber();

    // binary search needs a sorted array, so we sort a copy by id (the real list stays as it is)
    const int MAX_COPY = 50;
    Train copy[MAX_COPY];
    int n = trainCount;
    if (n > MAX_COPY) {
        n = MAX_COPY;
    }
    for (int i = 0; i < n; i++) {
        copy[i] = trains[i];
    }
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (copy[j].id > copy[j + 1].id) {
                Train temp = copy[j];
                copy[j] = copy[j + 1];
                copy[j + 1] = temp;
            }
        }
    }

    int pos = binarySearch(copy, n, id);
    if (pos == -1) {
        cout << "Train not found" << endl;
    } else {
        cout << "Found: ";
        copy[pos].display();
    }
}

// menu for a logged in passenger
void passengerMenu(User* me, Train trains[], int count, TicketList &tickets, WaitingQueue waitQueues[], UndoStack &undoStack, int &nextPnr, StationGraph &railMap) {
    SearchStack history;      // recent route searches of this login
    int choice = -1;
    while (choice != 0) {
        cout << endl;
        cout << "===== Passenger Menu: " << me->name << " =====" << endl;
        cout << "1. View all trains" << endl;
        cout << "2. Sort trains by departure time" << endl;
        cout << "3. Sort trains by fare" << endl;
        cout << "4. Search trains by route" << endl;
        cout << "5. Book a ticket" << endl;
        cout << "6. View my tickets" << endl;
        cout << "7. Find my ticket by PNR" << endl;
        cout << "8. Cancel my ticket" << endl;
        cout << "9. Undo my last booking" << endl;
        cout << "10. View undo history" << endl;
        cout << "11. View stations and tracks" << endl;
        cout << "12. Find a route" << endl;
        cout << "13. View my tickets sorted by fare" << endl;
        cout << "14. View a train's route (next / previous station)" << endl;
        cout << "15. Find the next departing trains after a time" << endl;
        cout << "16. View my recent route searches" << endl;
        cout << "17. Remove my last route search" << endl;
        cout << "18. View a train's seat map" << endl;
        cout << "19. Find a train by its id (binary search)" << endl;
        cout << "0. Logout" << endl;
        cout << "Enter your choice: ";
        choice = readNumber();

        if (choice == 1) {
            showAll(trains, count);
        } else if (choice == 2) {
            sortByDeparture(trains, count);
            showAll(trains, count);
        } else if (choice == 3) {
            sortByFare(trains, count);
            showAll(trains, count);
        } else if (choice == 4) {
            string from, to;
            cout << "From: ";
            cin >> from;
            cout << "To: ";
            cin >> to;
            searchByRoute(trains, count, from, to);
        } else if (choice == 5) {
            bookTicket(trains, count, tickets, nextPnr, waitQueues, undoStack, me);
            saveData(trains, count, tickets);
        } else if (choice == 6) {
            tickets.displayByOwner(me->username);
        } else if (choice == 7) {
            int pnr;
            cout << "Enter PNR: ";
            pnr = readNumber();
            Ticket* t = tickets.findByPnr(pnr);
            if (t == NULL || t->owner != me->username) {
                cout << "Ticket not found" << endl;
            } else {
                cout << "PNR " << t->pnr << " | " << t->passengerName
                     << " | Train " << t->trainId << " | " << t->source
                     << " to " << t->destination << " | Rs " << t->fare
                     << " | " << t->travelClass << " | Seat " << seatText(t->seat) << " | " << t->status << endl;
            }
        } else if (choice == 8) {
            cancelTicket(trains, count, tickets, waitQueues, undoStack, me->username);
            saveData(trains, count, tickets);
        } else if (choice == 9) {
            undoLastBooking(trains, count, tickets, waitQueues, undoStack);
            saveData(trains, count, tickets);
        } else if (choice == 10) {
            cout << "\n--- Undo History (most recent first) ---" << endl;
            undoStack.display();
        } else if (choice == 11) {
            railMap.display();
        } else if (choice == 12) {
            findRoute(railMap, history);
        } else if (choice == 13) {
            showMyTicketsInsertionSorted(tickets, me->username);
        } else if (choice == 14) {
            viewTrainRoute(trains, count, railMap);
        } else if (choice == 15) {
            showNextDepartures(trains, count);
        } else if (choice == 16) {
            cout << "Recent route searches (newest first):" << endl;
            history.display();
        } else if (choice == 17) {
            if (history.isEmpty()) {
                cout << "No searches to remove" << endl;
            } else {
                cout << "Removed: " << history.pop() << endl;
            }
        } else if (choice == 18) {
            viewSeatMap(trains, count, tickets);
        } else if (choice == 19) {
            findTrainById(trains, count);
        } else if (choice == 0) {
            cout << "Logged out" << endl;
        } else {
            cout << "Invalid choice, try again" << endl;
        }
    }
}

// admin: add a new train
void addTrain(Train trains[], int &count, int maxTrains, StationGraph &railMap) {
    if (count == maxTrains) {
        cout << "No more trains can be added" << endl;
        return;
    }

    // the new train gets the smallest id that is not used yet (the waiting queues use the id)
    int newId = 1;
    while (linearSearch(trains, count, newId) != -1) {
        newId++;
    }

    string name, source, destination;
    int departure, seats;
    cout << "Enter the train name: ";
    cin.ignore();
    getline(cin, name);
    cout << "Source station: ";
    cin >> source;
    cout << "Destination station: ";
    cin >> destination;
    cout << "Departure time (HHMM, for example 1430): ";
    departure = readNumber();
    cout << "Number of seats: ";
    seats = readNumber();

    if (name == "" || hasBar(name)) {
        cout << "Invalid name. It cannot be empty or contain the | character." << endl;
        return;
    }
    int a = railMap.findStation(source);
    int b = railMap.findStation(destination);
    if (a == -1 || b == -1) {
        cout << "Station not found. Add the station first." << endl;
        return;
    }
    if (a == b) {
        cout << "Source and destination must be different" << endl;
        return;
    }
    if (departure < 0 || departure > 2359 || departure % 100 > 59) {
        cout << "Invalid time" << endl;
        return;
    }
    if (seats < 1 || seats > SEAT_ROWS * SEAT_COLS) {
        cout << "A train needs between 1 and " << SEAT_ROWS * SEAT_COLS << " seats" << endl;
        return;
    }

    // the fare comes from the shortest route, so the stations must be connected
    int previous[MAX_STATIONS];
    int km = railMap.dfsShortest(a, b, previous);
    if (km == -1) {
        cout << "There is no route between these stations. Add a track first." << endl;
        return;
    }

    trains[count].id = newId;
    trains[count].name = name;
    trains[count].source = source;
    trains[count].destination = destination;
    trains[count].departure = departure;
    trains[count].fare = km * RATE_PER_KM;
    trains[count].seats = seats;
    count++;

    saveTrains(trains, count);
    cout << "Train added with id " << newId << " (" << km << " km, fare Rs " << km * RATE_PER_KM << ")" << endl;
}

// admin: remove a train that has no tickets
void removeTrain(Train trains[], int &count, TicketList &tickets) {
    int id;
    cout << "Enter the train id to remove: ";
    id = readNumber();

    int pos = linearSearch(trains, count, id);
    if (pos == -1) {
        cout << "Train not found" << endl;
        return;
    }
    if (tickets.countByTrain(id) > 0) {
        cout << "This train still has tickets. Cancel them first." << endl;
        return;
    }

    // move the trains after it one place back
    for (int i = pos; i < count - 1; i++) {
        trains[i] = trains[i + 1];
    }
    count--;
    saveTrains(trains, count);
    cout << "Train removed" << endl;
}

// admin: add a new station (it has no tracks yet)
void addStationByAdmin(StationGraph &railMap) {
    string name;
    cout << "Enter the new station name (one word): ";
    cin >> name;

    if (hasBar(name)) {
        cout << "Invalid name" << endl;
        return;
    }
    if (railMap.findStation(name) != -1) {
        cout << "This station already exists" << endl;
        return;
    }
    if (railMap.addStation(name) == -1) {
        cout << "The map is full, no more stations can be added" << endl;
        return;
    }
    saveStations(railMap);
    cout << "Station added. Now add a track to connect it." << endl;
}

// admin: add a track between two stations, or change its distance
void addTrackByAdmin(StationGraph &railMap, Train trains[], int trainCount) {
    string from, to;
    int km;
    cout << "First station: ";
    cin >> from;
    cout << "Second station: ";
    cin >> to;
    cout << "Distance in km: ";
    km = readNumber();

    int a = railMap.findStation(from);
    int b = railMap.findStation(to);
    if (a == -1 || b == -1) {
        cout << "Station not found" << endl;
        return;
    }
    if (a == b) {
        cout << "Choose two different stations" << endl;
        return;
    }
    if (km < 1 || km > 5000) {
        cout << "Invalid distance" << endl;
        return;
    }

    bool existed = (railMap.graph[a][b] != 0);
    railMap.addTrack(a, b, km);

    // distances changed, so the fares are calculated again
    updateFares(trains, trainCount, railMap);
    saveStations(railMap);
    saveTrains(trains, trainCount);
    if (existed) {
        cout << "Track updated" << endl;
    } else {
        cout << "Track added" << endl;
    }
}

// admin: remove a station if no train needs it
void removeStationByAdmin(StationGraph &railMap, Train trains[], int trainCount) {
    string name;
    cout << "Enter the station to remove: ";
    cin >> name;

    int index = railMap.findStation(name);
    if (index == -1) {
        cout << "Station not found" << endl;
        return;
    }

    // a train cannot lose its first or last station
    for (int i = 0; i < trainCount; i++) {
        if (trains[i].source == name || trains[i].destination == name) {
            cout << "Train " << trains[i].name << " uses this station, remove the train first" << endl;
            return;
        }
    }

    // keep a copy, so we can go back if the removal breaks a train's route
    StationGraph backup = railMap;
    railMap.removeStation(index);

    for (int i = 0; i < trainCount; i++) {
        int a = railMap.findStation(trains[i].source);
        int b = railMap.findStation(trains[i].destination);
        int previous[MAX_STATIONS];
        if (a == -1 || b == -1 || railMap.dfsShortest(a, b, previous) == -1) {
            railMap = backup;
            cout << "Cannot remove: train " << trains[i].name << " would have no route" << endl;
            return;
        }
    }

    updateFares(trains, trainCount, railMap);
    saveStations(railMap);
    saveTrains(trains, trainCount);
    cout << "Station " << name << " removed" << endl;
}

// admin: trains sorted by number of bookings, most booked first (insertion sort)
void showMostBookedTrains(Train trains[], int trainCount, TicketList &tickets) {
    if (trainCount == 0) {
        cout << "No trains" << endl;
        return;
    }
    const int MAX_REPORT = 50;
    int index[MAX_REPORT];       // position of the train in the trains array
    int bookings[MAX_REPORT];    // how many tickets it has (confirmed + waiting)

    int n = trainCount;
    if (n > MAX_REPORT) {
        n = MAX_REPORT;
    }
    for (int i = 0; i < n; i++) {
        index[i] = i;
        bookings[i] = tickets.countByTrain(trains[i].id);
    }

    // insertion sort, biggest number of bookings first
    for (int i = 1; i < n; i++) {
        int keyBookings = bookings[i];
        int keyIndex = index[i];
        int j = i - 1;
        while (j >= 0 && bookings[j] < keyBookings) {
            bookings[j + 1] = bookings[j];
            index[j + 1] = index[j];
            j--;
        }
        bookings[j + 1] = keyBookings;
        index[j + 1] = keyIndex;
    }

    cout << "Most booked trains:" << endl;
    for (int i = 0; i < n; i++) {
        int t = index[i];
        int confirmed = tickets.countConfirmedByTrain(trains[t].id);
        cout << i + 1 << ". " << trains[t].name << " (train " << trains[t].id << "): "
             << bookings[i] << " bookings (" << confirmed << " confirmed, "
             << bookings[i] - confirmed << " waiting)" << endl;
    }
}

// menu for the admin
void adminMenu(Train trains[], int &count, int maxTrains, TicketList &tickets, WaitingQueue waitQueues[], UndoStack &undoStack, UserMap &users, StationGraph &railMap) {
    int choice = -1;
    while (choice != 0) {
        cout << endl;
        cout << "===== Admin Menu =====" << endl;
        cout << "1. View all trains" << endl;
        cout << "2. View all tickets" << endl;
        cout << "3. View waiting lists" << endl;
        cout << "4. View all passengers (sorted by username)" << endl;
        cout << "5. Cancel any ticket" << endl;
        cout << "6. Delete a passenger account" << endl;
        cout << "7. View PNR hash map" << endl;
        cout << "8. View stations and tracks" << endl;
        cout << "9. Search a passenger by username" << endl;
        cout << "10. View passenger tree (traversals)" << endl;
        cout << "11. View all tickets sorted by fare" << endl;
        cout << "12. Add a train" << endl;
        cout << "13. Remove a train" << endl;
        cout << "14. Add a station" << endl;
        cout << "15. Add or change a track" << endl;
        cout << "16. Remove a station" << endl;
        cout << "17. Most booked trains report" << endl;
        cout << "0. Logout" << endl;
        cout << "Enter your choice: ";
        choice = readNumber();

        if (choice == 1) {
            showAll(trains, count);
        } else if (choice == 2) {
            tickets.display();
        } else if (choice == 3) {
            showWaitingLists(trains, count, waitQueues);
        } else if (choice == 4) {
            users.displayPassengers();
        } else if (choice == 5) {
            cancelTicket(trains, count, tickets, waitQueues, undoStack, "");
            saveData(trains, count, tickets);
        } else if (choice == 6) {
            string username;
            cout << "Enter the username to delete: ";
            cin >> username;
            User* u = users.search(username);
            if (u == NULL || u->role != "PASSENGER") {
                cout << "No passenger with that username" << endl;
            } else if (tickets.countByOwner(username) > 0) {
                cout << "This passenger still has tickets. Cancel them first." << endl;
            } else {
                users.remove(username);
                saveUsers(users);
                cout << "Passenger " << username << " deleted" << endl;
            }
        } else if (choice == 7) {
            tickets.displayHash();
        } else if (choice == 8) {
            railMap.display();
        } else if (choice == 9) {
            string username;
            cout << "Enter the username: ";
            cin >> username;
            int steps;
            PassengerNode* p = users.tree.search(username, steps);
            if (p == NULL) {
                cout << "Passenger not found (checked " << steps << " nodes)" << endl;
            } else {
                cout << "Found: " << p->name << " | username: " << p->username
                     << " (checked " << steps << " nodes)" << endl;
            }
        } else if (choice == 10) {
            users.tree.showTraversals();
        } else if (choice == 11) {
            showAllTicketsMergeSorted(tickets);
        } else if (choice == 12) {
            addTrain(trains, count, maxTrains, railMap);
        } else if (choice == 13) {
            removeTrain(trains, count, tickets);
        } else if (choice == 14) {
            addStationByAdmin(railMap);
        } else if (choice == 15) {
            addTrackByAdmin(railMap, trains, count);
        } else if (choice == 16) {
            removeStationByAdmin(railMap, trains, count);
        } else if (choice == 17) {
            showMostBookedTrains(trains, count, tickets);
        } else if (choice == 0) {
            cout << "Logged out" << endl;
        } else {
            cout << "Invalid choice, try again" << endl;
        }
    }
}

// ====================================================================
// ACKNOWLEDGEMENT: This code below was built with assistance from Ai
// ===================================================================
// WEB SERVER (only built with -DWEB_SERVER)
// The browser page asks, these functions answer with JSON text.
// All the real work is done by the same classes as the console version.
// ====================================================================
#ifdef WEB_SERVER

// turn text into a safe JSON string, with quotes
string jsonText(string text) {
    string result = "\"";
    for (int i = 0; i < (int)text.size(); i++) {
        char c = text[i];
        if (c == '"') {
            result += "\\\"";
        } else if (c == '\\') {
            result += "\\\\";
        } else if (c == '\n') {
            result += "\\n";
        } else if ((unsigned char)c >= 32) {
            result += c;
        }
    }
    result += "\"";
    return result;
}

// a time like 915 becomes "09:15"
string timeString(int t) {
    int h = t / 100;
    int m = t % 100;
    string result = "";
    if (h < 10) result += "0";
    result += to_string(h) + ":";
    if (m < 10) result += "0";
    result += to_string(m);
    return result;
}

// ---------- sessions: closed hashing with linear probing ----------
// the next slots to try are: h, h+1, h+2, ...
const int SESSION_TABLE_SIZE = 101;
const int MAX_SESSIONS = 80;

class SessionSlot {
public:
    string token;
    string username;
    int state;        // SLOT_EMPTY, SLOT_USED or SLOT_DELETED
    UndoStack undoStack;
    SearchStack searchHistory;
};

class SessionMap {
public:
    SessionSlot table[SESSION_TABLE_SIZE];
    int used;

    SessionMap() {
        used = 0;
        for (int i = 0; i < SESSION_TABLE_SIZE; i++) {
            table[i].state = SLOT_EMPTY;
        }
    }

    int hashFunction(string token) {
        int sum = 0;
        for (int i = 0; i < (int)token.size(); i++) {
            sum = sum + (unsigned char)token[i];
        }
        return sum % SESSION_TABLE_SIZE;
    }

    bool isFull() {
        return used >= MAX_SESSIONS;
    }

    // add a login, returns false if there is no room
    bool insert(string token, string username) {
        if (isFull()) {
            return false;
        }
        int start = hashFunction(token);
        for (int i = 0; i < SESSION_TABLE_SIZE; i++) {
            int slot = (start + i) % SESSION_TABLE_SIZE;
            if (table[slot].state != SLOT_USED) {
                while (!table[slot].undoStack.isEmpty()) {
                    table[slot].undoStack.pop();
                }
                table[slot].searchHistory = SearchStack();
                table[slot].token = token;
                table[slot].username = username;
                table[slot].state = SLOT_USED;
                used++;
                return true;
            }
        }
        return false;
    }

    // find the slot of a token, returns -1 if the token is not valid
    int findSlot(string token) {
        if (token == "") return -1;
        int start = hashFunction(token);
        for (int i = 0; i < SESSION_TABLE_SIZE; i++) {
            int slot = (start + i) % SESSION_TABLE_SIZE;
            if (table[slot].state == SLOT_EMPTY) {
                return -1;
            }
            if (table[slot].state == SLOT_USED && table[slot].token == token) {
                return slot;
            }
        }
        return -1;
    }

    // returns the username of this token, or "" if the token is not valid
    string find(string token) {
        int slot = findSlot(token);
        if (slot == -1) {
            return "";
        }
        return table[slot].username;
    }

    void remove(string token) {
        int slot = findSlot(token);
        if (slot != -1) {
            while (!table[slot].undoStack.isEmpty()) {
                table[slot].undoStack.pop();
            }
            table[slot].searchHistory = SearchStack();
            table[slot].state = SLOT_DELETED;
            used--;
        }
    }

    void removePnrFromAll(int pnr) {
        for (int i = 0; i < SESSION_TABLE_SIZE; i++) {
            if (table[i].state == SLOT_USED) {
                table[i].undoStack.remove(pnr);
            }
        }
    }
};

// make a random token for a login
string makeToken() {
    string letters = "abcdefghijklmnopqrstuvwxyz0123456789";
    string token = "";
    for (int i = 0; i < 24; i++) {
        token += letters[rand() % letters.size()];
    }
    return token;
}

int parseIntSafe(const string &text, int fallback = -1) {
    if (text == "") return fallback;
    int start = 0;
    if (text[0] == '-') {
        if (text.size() == 1) return fallback;
        start = 1;
    }
    for (int i = start; i < (int)text.size(); i++) {
        if (text[i] < '0' || text[i] > '9') return fallback;
    }
    try {
        return stoi(text);
    } catch (...) {
        return fallback;
    }
}

string ticketJson(Ticket* t) {
    return "{\"pnr\":" + to_string(t->pnr)
         + ",\"passengerName\":" + jsonText(t->passengerName)
         + ",\"trainId\":" + to_string(t->trainId)
         + ",\"source\":" + jsonText(t->source)
         + ",\"destination\":" + jsonText(t->destination)
         + ",\"fare\":" + to_string(t->fare)
         + ",\"status\":" + jsonText(t->status)
         + ",\"owner\":" + jsonText(t->owner)
         + ",\"seat\":" + to_string(t->seat)
         + ",\"seatLabel\":" + jsonText(seatText(t->seat))
         + ",\"travelClass\":" + jsonText(t->travelClass) + "}";
}

string trainJson(const Train &t) {
    return "{\"id\":" + to_string(t.id)
         + ",\"name\":" + jsonText(t.name)
         + ",\"source\":" + jsonText(t.source)
         + ",\"destination\":" + jsonText(t.destination)
         + ",\"departure\":" + jsonText(timeString(t.departure))
         + ",\"departureRaw\":" + to_string(t.departure)
         + ",\"fare\":" + to_string(t.fare)
         + ",\"seats\":" + to_string(t.seats) + "}";
}

string drainNotificationsJson(const string &username) {
    string arr = "[";
    int total = notifications.size;
    bool first = true;
    for (int i = 0; i < total; i++) {
        Notification n = notifications.dequeue();
        if (n.username == username) {
            if (!first) arr += ",";
            arr += jsonText(n.message);
            first = false;
        } else {
            notifications.enqueue(n.username, n.message);
        }
    }
    arr += "]";
    return arr;
}

void collectInorderJson(PassengerNode* node, string &arr, bool &first) {
    if (node == NULL) return;
    collectInorderJson(node->left, arr, first);
    if (!first) arr += ",";
    arr += "{\"username\":" + jsonText(node->username) + ",\"name\":" + jsonText(node->name) + "}";
    first = false;
    collectInorderJson(node->right, arr, first);
}

void collectTraversalNames(PassengerNode* node, int mode, string &arr, bool &first) {
    if (node == NULL) return;
    if (mode == 1) { // preorder
        if (!first) arr += ",";
        arr += jsonText(node->username);
        first = false;
    }
    collectTraversalNames(node->left, mode, arr, first);
    if (mode == 0) { // inorder
        if (!first) arr += ",";
        arr += jsonText(node->username);
        first = false;
    }
    collectTraversalNames(node->right, mode, arr, first);
    if (mode == 2) { // postorder
        if (!first) arr += ",";
        arr += jsonText(node->username);
        first = false;
    }
}

// shared web cancellation & waiting-list promotion helper
bool cancelTicketWeb(Train trains[], int trainCount, TicketList &tickets, WaitingQueue waitQueues[],
                     SessionMap &sessions, int pnr, string requiredOwner,
                     string &outMessage, int &outPromotedPnr) {
    outPromotedPnr = -1;
    Ticket* t = tickets.findByPnr(pnr);
    if (t == NULL) {
        outMessage = "Ticket not found";
        return false;
    }
    if (requiredOwner != "" && t->owner != requiredOwner) {
        outMessage = "This ticket does not belong to you";
        return false;
    }

    if (t->status == "CONFIRMED") {
        int pos = linearSearch(trains, trainCount, t->trainId);
        if (!waitQueues[t->trainId].isEmpty()) {
            int promotedPnr = waitQueues[t->trainId].dequeue();
            Ticket* promoted = tickets.findByPnr(promotedPnr);
            if (promoted != NULL) {
                promoted->status = "CONFIRMED";
                promoted->seat = t->seat;
                outPromotedPnr = promotedPnr;
                notifications.enqueue(
                    promoted->owner,
                    "Your ticket PNR " + to_string(promotedPnr) + " moved from the waiting list to CONFIRMED, seat " + seatText(promoted->seat)
                );
            }
        } else if (pos != -1) {
            trains[pos].seats++;
        }
    } else if (t->status == "WAITING") {
        waitQueues[t->trainId].remove(pnr);
    }

    sessions.removePnrFromAll(pnr);
    tickets.removeByPnr(pnr);
    saveData(trains, trainCount, tickets);
    outMessage = "Ticket PNR " + to_string(pnr) + " cancelled";
    if (outPromotedPnr != -1) {
        outMessage += ". PNR " + to_string(outPromotedPnr) + " promoted from waiting list.";
    }
    return true;
}

// only one request is handled at a time, so the data is never changed by two requests together
mutex appLock;

// start the server and wait for requests from the browser
void runWebServer(Train trains[], int &count, int maxTrains, TicketList &tickets, WaitingQueue waitQueues[],
                  UndoStack &undoStack, UserMap &users, StationGraph &railMap, int &nextPnr) {
    srand((unsigned)time(NULL));
    SessionMap sessions;
    httplib::Server server;

    // the web page files are in the ui folder
    server.set_default_headers({{"Cache-Control", "no-store, no-cache, must-revalidate"}});
    if (!server.set_mount_point("/", "./ui")) {
        if (!server.set_mount_point("/", "../ui")) {
            cout << "Warning: could not find the ui folder from current directory." << endl;
        }
    }

    auto authUser = [&](const httplib::Request &req, int *outSlot = NULL) -> User* {
        int slot = sessions.findSlot(req.get_header_value("X-Token"));
        if (slot == -1) return NULL;
        if (outSlot != NULL) *outSlot = slot;
        return users.search(sessions.table[slot].username);
    };

    // register a new passenger
    server.Post("/api/register", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        string name = req.get_param_value("name");
        string username = req.get_param_value("username");
        string password = req.get_param_value("password");

        string answer;
        if (name == "" || username == "" || password == "" || hasBar(name) || hasBar(username) || hasBar(password)) {
            answer = "{\"ok\":false,\"message\":\"Fill in every field. The | character is not allowed.\"}";
        } else if (users.isFull()) {
            answer = "{\"ok\":false,\"message\":\"The user limit has been reached\"}";
        } else {
            User u;
            u.name = name;
            u.username = username;
            u.password = hashPassword(password);
            u.role = "PASSENGER";
            if (users.insert(u) == false) {
                answer = "{\"ok\":false,\"message\":\"That username is already taken\"}";
            } else {
                saveUsers(users);
                answer = "{\"ok\":true,\"message\":\"Account created. You can sign in now.\"}";
            }
        }
        res.set_content(answer, "application/json");
    });

    // login: check the password, then give the browser a token
    server.Post("/api/login", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        string username = req.get_param_value("username");
        string password = req.get_param_value("password");

        User* u = users.search(username);
        string answer;
        if (u == NULL || u->password != hashPassword(password)) {
            answer = "{\"ok\":false,\"message\":\"Wrong username or password\"}";
        } else if (sessions.isFull()) {
            answer = "{\"ok\":false,\"message\":\"The server is busy, try again later\"}";
        } else {
            string token = makeToken();
            sessions.insert(token, u->username);
            string notifs = drainNotificationsJson(u->username);
            answer = "{\"ok\":true,\"token\":" + jsonText(token) + ",\"name\":" + jsonText(u->name)
                   + ",\"username\":" + jsonText(u->username) + ",\"role\":" + jsonText(u->role)
                   + ",\"notifications\":" + notifs + "}";
        }
        res.set_content(answer, "application/json");
    });

    // who is logged in with this token?
    server.Get("/api/me", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* u = authUser(req);
        string answer;
        if (u == NULL) {
            answer = "{\"ok\":false}";
        } else {
            string notifs = drainNotificationsJson(u->username);
            answer = "{\"ok\":true,\"name\":" + jsonText(u->name) + ",\"username\":" + jsonText(u->username)
                   + ",\"role\":" + jsonText(u->role) + ",\"notifications\":" + notifs + "}";
        }
        res.set_content(answer, "application/json");
    });

    // poll waiting notifications for the current user
    server.Get("/api/notifications", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* u = authUser(req);
        if (u == NULL) {
            res.set_content("{\"ok\":false,\"notifications\":[]}", "application/json");
            return;
        }
        res.set_content("{\"ok\":true,\"notifications\":" + drainNotificationsJson(u->username) + "}", "application/json");
    });

    // logout: forget the token
    server.Post("/api/logout", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        sessions.remove(req.get_header_value("X-Token"));
        res.set_content("{\"ok\":true}", "application/json");
    });

    // trains list with optional sort (dep, fare, id), route filter (from, to), or binary search by id
    server.Get("/api/trains", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        Train copy[50];
        int n = count;
        if (n > 50) n = 50;
        for (int i = 0; i < n; i++) copy[i] = trains[i];

        string sortMode = req.get_param_value("sort");
        string from = req.get_param_value("from");
        string to = req.get_param_value("to");
        string idParam = req.get_param_value("id");

        if (idParam != "") {
            int targetId = parseIntSafe(idParam, -1);
            for (int i = 0; i < n - 1; i++) {
                for (int j = 0; j < n - i - 1; j++) {
                    if (copy[j].id > copy[j + 1].id) {
                        Train tmp = copy[j]; copy[j] = copy[j + 1]; copy[j + 1] = tmp;
                    }
                }
            }
            int low = 0, high = n - 1, foundPos = -1;
            while (low <= high) {
                int mid = (low + high) / 2;
                if (copy[mid].id == targetId) { foundPos = mid; break; }
                else if (copy[mid].id < targetId) low = mid + 1;
                else high = mid - 1;
            }
            string answer = "{\"ok\":true,\"trains\":[";
            if (foundPos != -1) answer += trainJson(copy[foundPos]);
            answer += "]}";
            res.set_content(answer, "application/json");
            return;
        }

        if (sortMode == "dep") {
            sortByDeparture(copy, n);
        } else if (sortMode == "fare") {
            sortByFare(copy, n);
        }

        string answer = "{\"ok\":true,\"trains\":[";
        bool first = true;
        for (int i = 0; i < n; i++) {
            if (from != "" && copy[i].source != from) continue;
            if (to != "" && copy[i].destination != to) continue;
            if (!first) answer += ",";
            answer += trainJson(copy[i]);
            first = false;
        }
        answer += "]}";
        res.set_content(answer, "application/json");
    });

    // seat map for a train (2D array)
    server.Get("/api/trains/seats", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int id = parseIntSafe(req.get_param_value("id"), -1);
        int pos = linearSearch(trains, count, id);
        if (pos == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Train not found\"}", "application/json");
            return;
        }
        bool taken[SEAT_ROWS][SEAT_COLS];
        buildSeatGrid(tickets, id, taken);
        int capacity = trains[pos].seats + tickets.countConfirmedByTrain(id);
        int rows = (capacity + SEAT_COLS - 1) / SEAT_COLS;

        string answer = "{\"ok\":true,\"train\":" + trainJson(trains[pos])
                      + ",\"capacity\":" + to_string(capacity)
                      + ",\"rows\":" + to_string(rows)
                      + ",\"cols\":" + to_string(SEAT_COLS)
                      + ",\"waitCount\":" + to_string(waitQueues[id].size)
                      + ",\"seats\":[";
        for (int s = 0; s < capacity; s++) {
            if (s > 0) answer += ",";
            bool isTaken = taken[s / SEAT_COLS][s % SEAT_COLS];
            answer += "{\"index\":" + to_string(s)
                    + ",\"label\":" + jsonText(seatText(s))
                    + ",\"taken\":" + string(isTaken ? "true" : "false") + "}";
        }
        answer += "]}";
        res.set_content(answer, "application/json");
    });

    // doubly linked list route of a train
    server.Get("/api/trains/route", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int id = parseIntSafe(req.get_param_value("id"), -1);
        int pos = linearSearch(trains, count, id);
        if (pos == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Train not found\"}", "application/json");
            return;
        }
        int a = railMap.findStation(trains[pos].source);
        int b = railMap.findStation(trains[pos].destination);
        if (a == -1 || b == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Train stations are not on the map\"}", "application/json");
            return;
        }
        int previous[MAX_STATIONS];
        int km = railMap.dfsShortest(a, b, previous);
        if (km == -1) {
            res.set_content("{\"ok\":false,\"message\":\"No route found for this train\"}", "application/json");
            return;
        }

        RouteList route;
        buildRoute(route, railMap, previous, b);
        string answer = "{\"ok\":true,\"train\":" + trainJson(trains[pos]) + ",\"totalKm\":" + to_string(km) + ",\"stops\":[";
        RouteNode* cur = route.head;
        bool first = true;
        while (cur != NULL) {
            if (!first) answer += ",";
            answer += "{\"station\":" + jsonText(cur->station) + ",\"km\":" + to_string(cur->km) + "}";
            first = false;
            cur = cur->next;
        }
        answer += "]}";
        route.clear();
        res.set_content(answer, "application/json");
    });

    // circular linked list: next 3 departures after HHMM
    server.Get("/api/departures/next", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int t = parseIntSafe(req.get_param_value("time"), -1);
        if (t < 0 || t > 2359 || t % 100 > 59) {
            res.set_content("{\"ok\":false,\"message\":\"Enter time as HHMM (e.g. 0930 or 1430)\"}", "application/json");
            return;
        }
        DepartureCircle circle;
        for (int i = 0; i < count; i++) {
            circle.insertSorted(trains[i].id, trains[i].name, trains[i].departure);
        }
        if (circle.head == NULL) {
            res.set_content("{\"ok\":true,\"departures\":[]}", "application/json");
            return;
        }
        DepartureNode* start = circle.head;
        bool nextDay = true;
        DepartureNode* temp = circle.head;
        for (int i = 0; i < circle.size; i++) {
            if (temp->departure >= t) {
                start = temp;
                nextDay = false;
                break;
            }
            temp = temp->next;
        }
        int howMany = circle.size < 3 ? circle.size : 3;
        DepartureNode* p = start;
        string answer = "{\"ok\":true,\"after\":" + jsonText(timeString(t)) + ",\"departures\":[";
        for (int i = 0; i < howMany; i++) {
            if (i > 0) answer += ",";
            answer += "{\"trainId\":" + to_string(p->trainId)
                    + ",\"name\":" + jsonText(p->name)
                    + ",\"departure\":" + jsonText(timeString(p->departure))
                    + ",\"nextDay\":" + string(nextDay ? "true" : "false") + "}";
            if (p->next->departure < p->departure) {
                nextDay = true;
            }
            p = p->next;
        }
        answer += "]}";
        circle.clear();
        res.set_content(answer, "application/json");
    });

    // station graph: stations & tracks
    server.Get("/api/network", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        string answer = "{\"ok\":true,\"stations\":[";
        for (int i = 0; i < railMap.count; i++) {
            if (i > 0) answer += ",";
            answer += jsonText(railMap.names[i]);
        }
        answer += "],\"tracks\":[";
        bool first = true;
        for (int i = 0; i < railMap.count; i++) {
            for (int j = i + 1; j < railMap.count; j++) {
                if (railMap.graph[i][j] != 0) {
                    if (!first) answer += ",";
                    answer += "{\"from\":" + jsonText(railMap.names[i])
                            + ",\"to\":" + jsonText(railMap.names[j])
                            + ",\"km\":" + to_string(railMap.graph[i][j]) + "}";
                    first = false;
                }
            }
        }
        answer += "]}";
        res.set_content(answer, "application/json");
    });

    // route finder: BFS (fewest stops) or DFS shortest distance
    server.Get("/api/route", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        string from = req.get_param_value("from");
        string to = req.get_param_value("to");
        string mode = req.get_param_value("mode");
        int a = railMap.findStation(from);
        int b = railMap.findStation(to);
        if (a == -1 || b == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Station not found\"}", "application/json");
            return;
        }
        if (a == b) {
            res.set_content("{\"ok\":false,\"message\":\"Choose two different stations\"}", "application/json");
            return;
        }

        int previous[MAX_STATIONS];
        int km;
        string kind;
        if (mode == "fewest") {
            km = railMap.bfs(a, b, previous);
            kind = "fewest stops";
        } else {
            km = railMap.dfsShortest(a, b, previous);
            kind = "shortest distance";
        }
        if (km == -1) {
            res.set_content("{\"ok\":false,\"message\":\"No route found between these stations\"}", "application/json");
            return;
        }

        RouteList route;
        buildRoute(route, railMap, previous, b);
        string pathJson = "[";
        RouteNode* cur = route.head;
        bool first = true;
        while (cur != NULL) {
            if (!first) pathJson += ",";
            pathJson += "{\"station\":" + jsonText(cur->station) + ",\"km\":" + to_string(cur->km) + "}";
            first = false;
            cur = cur->next;
        }
        pathJson += "]";
        route.clear();

        int slot = -1;
        if (authUser(req, &slot) != NULL && slot != -1) {
            sessions.table[slot].searchHistory.push(from + " to " + to + " (" + kind + ", " + to_string(km) + " km)");
        }

        string answer = "{\"ok\":true,\"mode\":" + jsonText(kind)
                      + ",\"tracks\":" + to_string(railMap.pathTracks(previous, b))
                      + ",\"km\":" + to_string(km)
                      + ",\"fare\":" + to_string(km * RATE_PER_KM)
                      + ",\"path\":" + pathJson + "}";
        res.set_content(answer, "application/json");
    });

    // recent route searches stack
    server.Get("/api/searches", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int slot = -1;
        if (authUser(req, &slot) == NULL) {
            res.set_content("{\"ok\":true,\"items\":[]}", "application/json");
            return;
        }
        SearchStack &st = sessions.table[slot].searchHistory;
        string answer = "{\"ok\":true,\"items\":[";
        bool first = true;
        for (int i = st.top; i >= 0; i--) {
            if (!first) answer += ",";
            answer += jsonText(st.items[i]);
            first = false;
        }
        answer += "]}";
        res.set_content(answer, "application/json");
    });

    server.Post("/api/searches/pop", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int slot = -1;
        if (authUser(req, &slot) == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Sign in required\"}", "application/json");
            return;
        }
        SearchStack &st = sessions.table[slot].searchHistory;
        if (st.isEmpty()) {
            res.set_content("{\"ok\":false,\"message\":\"No searches to remove\"}", "application/json");
            return;
        }
        string removed = st.pop();
        res.set_content("{\"ok\":true,\"removed\":" + jsonText(removed) + "}", "application/json");
    });

    // book a ticket
    server.Post("/api/book", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int slot = -1;
        User* me = authUser(req, &slot);
        if (me == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Please sign in to book a ticket\"}", "application/json");
            return;
        }
        int id = parseIntSafe(req.get_param_value("trainId"), -1);
        int pos = linearSearch(trains, count, id);
        if (pos == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Train not found\"}", "application/json");
            return;
        }
        string travelClass = req.get_param_value("travelClass");
        int fare = trains[pos].fare;
        if (travelClass == "BUSINESS") {
            fare = trains[pos].fare * 3 / 2;
        } else {
            travelClass = "ECONOMY";
        }

        string seatParam = req.get_param_value("seat");
        string status = "WAITING";
        int seat = -1;
        if (trains[pos].seats > 0) {
            bool taken[SEAT_ROWS][SEAT_COLS];
            buildSeatGrid(tickets, id, taken);
            int capacity = trains[pos].seats + tickets.countConfirmedByTrain(id);
            if (seatParam == "" || seatParam == "auto") {
                for (int s = 0; s < capacity; s++) {
                    if (!taken[s / SEAT_COLS][s % SEAT_COLS]) {
                        seat = s;
                        break;
                    }
                }
            } else {
                seat = seatFromText(seatParam, capacity);
                if (seat == -1) {
                    res.set_content("{\"ok\":false,\"message\":\"Invalid seat selection\"}", "application/json");
                    return;
                }
                if (taken[seat / SEAT_COLS][seat % SEAT_COLS]) {
                    res.set_content("{\"ok\":false,\"message\":\"That seat is already booked\"}", "application/json");
                    return;
                }
            }
            if (seat == -1) {
                res.set_content("{\"ok\":false,\"message\":\"No free seats available\"}", "application/json");
                return;
            }
            trains[pos].seats--;
            status = "CONFIRMED";
        }

        int bookedPnr = nextPnr;
        tickets.addTicket(bookedPnr, me->name, id, trains[pos].source, trains[pos].destination,
                          fare, status, me->username, seat, travelClass);
        int queuePos = 0;
        if (status == "WAITING") {
            waitQueues[id].enqueue(bookedPnr);
            queuePos = waitQueues[id].size;
        }
        sessions.table[slot].undoStack.push(bookedPnr);
        nextPnr++;
        saveData(trains, count, tickets);

        Ticket* created = tickets.findByPnr(bookedPnr);
        string msg = status == "CONFIRMED"
            ? ("Confirmed! PNR " + to_string(bookedPnr) + ", seat " + seatText(seat))
            : ("Train full. Added to waiting list at position #" + to_string(queuePos) + " (PNR " + to_string(bookedPnr) + ")");
        res.set_content("{\"ok\":true,\"message\":" + jsonText(msg) + ",\"queuePos\":" + to_string(queuePos)
                      + ",\"ticket\":" + ticketJson(created) + "}", "application/json");
    });

    // my tickets (optional sort=fare via insertionSortByFare)
    server.Get("/api/tickets/my", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int slot = -1;
        User* me = authUser(req, &slot);
        if (me == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Sign in required\"}", "application/json");
            return;
        }
        Ticket* arr[MAX_TICKETS];
        int n = tickets.toArray(arr, MAX_TICKETS, me->username);
        if (req.get_param_value("sort") == "fare" && n > 1) {
            insertionSortByFare(arr, n);
        }
        string answer = "{\"ok\":true,\"tickets\":[";
        for (int i = 0; i < n; i++) {
            if (i > 0) answer += ",";
            answer += ticketJson(arr[i]);
        }
        answer += "],\"undoStack\":[";
        StackNode* sn = sessions.table[slot].undoStack.top;
        bool first = true;
        while (sn != NULL) {
            if (!first) answer += ",";
            answer += to_string(sn->pnr);
            first = false;
            sn = sn->next;
        }
        answer += "]}";
        res.set_content(answer, "application/json");
    });

    // O(1) PNR hash map lookup
    server.Get("/api/tickets/lookup", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Sign in required\"}", "application/json");
            return;
        }
        int pnr = parseIntSafe(req.get_param_value("pnr"), -1);
        Ticket* t = tickets.findByPnr(pnr);
        if (t == NULL || (me->role != "ADMIN" && t->owner != me->username)) {
            res.set_content("{\"ok\":false,\"message\":\"Ticket not found\"}", "application/json");
            return;
        }
        res.set_content("{\"ok\":true,\"ticket\":" + ticketJson(t) + "}", "application/json");
    });

    // cancel a ticket
    server.Post("/api/tickets/cancel", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Sign in required\"}", "application/json");
            return;
        }
        int pnr = parseIntSafe(req.get_param_value("pnr"), -1);
        string requiredOwner = (me->role == "ADMIN") ? "" : me->username;
        string msg;
        int promoted = -1;
        bool ok = cancelTicketWeb(trains, count, tickets, waitQueues, sessions, pnr, requiredOwner, msg, promoted);
        res.set_content("{\"ok\":" + string(ok ? "true" : "false") + ",\"message\":" + jsonText(msg)
                      + ",\"promotedPnr\":" + to_string(promoted) + "}", "application/json");
    });

    // undo last booking (session UndoStack)
    server.Post("/api/tickets/undo", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        int slot = -1;
        User* me = authUser(req, &slot);
        if (me == NULL) {
            res.set_content("{\"ok\":false,\"message\":\"Sign in required\"}", "application/json");
            return;
        }
        UndoStack &st = sessions.table[slot].undoStack;
        if (st.isEmpty()) {
            res.set_content("{\"ok\":false,\"message\":\"Nothing to undo\"}", "application/json");
            return;
        }
        int pnr = st.pop();
        string msg;
        int promoted = -1;
        bool ok = cancelTicketWeb(trains, count, tickets, waitQueues, sessions, pnr, "", msg, promoted);
        if (ok) {
            msg = "Undid booking PNR " + to_string(pnr) + (promoted != -1 ? ". PNR " + to_string(promoted) + " promoted." : "");
        }
        res.set_content("{\"ok\":" + string(ok ? "true" : "false") + ",\"message\":" + jsonText(msg) + "}", "application/json");
    });

    // admin overview: merge-sorted tickets, waiting queues, PNR hash buckets, passenger BST, most booked report
    server.Get("/api/admin/overview", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }

        Ticket* arr[MAX_TICKETS];
        Ticket* temp[MAX_TICKETS];
        int tn = tickets.toArray(arr, MAX_TICKETS, "");
        if (req.get_param_value("sort") == "fare" && tn > 1) {
            mergeSort(arr, temp, 0, tn - 1);
        }
        string ticketsJson = "[";
        for (int i = 0; i < tn; i++) {
            if (i > 0) ticketsJson += ",";
            ticketsJson += ticketJson(arr[i]);
        }
        ticketsJson += "]";

        string waitJson = "[";
        for (int i = 0; i < count; i++) {
            if (i > 0) waitJson += ",";
            waitJson += "{\"trainId\":" + to_string(trains[i].id)
                      + ",\"trainName\":" + jsonText(trains[i].name)
                      + ",\"pnrs\":[";
            QueueNode* q = waitQueues[trains[i].id].front;
            bool firstQ = true;
            while (q != NULL) {
                if (!firstQ) waitJson += ",";
                waitJson += to_string(q->pnr);
                firstQ = false;
                q = q->next;
            }
            waitJson += "]}";
        }
        waitJson += "]";

        string hashJson = "[";
        bool firstH = true;
        for (int i = 0; i < HASH_SIZE; i++) {
            if (tickets.table[i] != NULL) {
                if (!firstH) hashJson += ",";
                hashJson += "{\"bucket\":" + to_string(i) + ",\"pnrs\":[";
                HashNode* h = tickets.table[i];
                bool firstN = true;
                while (h != NULL) {
                    if (!firstN) hashJson += ",";
                    hashJson += to_string(h->pnr);
                    firstN = false;
                    h = h->next;
                }
                hashJson += "]}";
                firstH = false;
            }
        }
        hashJson += "]";

        string paxJson = "[";
        bool firstP = true;
        collectInorderJson(users.tree.root, paxJson, firstP);
        paxJson += "]";

        string inArr = "[", preArr = "[", postArr = "[";
        bool f0 = true, f1 = true, f2 = true;
        collectTraversalNames(users.tree.root, 0, inArr, f0);
        collectTraversalNames(users.tree.root, 1, preArr, f1);
        collectTraversalNames(users.tree.root, 2, postArr, f2);
        inArr += "]"; preArr += "]"; postArr += "]";

        string searchUser = req.get_param_value("searchUser");
        string searchJson = "null";
        if (searchUser != "") {
            int steps = 0;
            PassengerNode* found = users.tree.search(searchUser, steps);
            if (found != NULL) {
                searchJson = "{\"found\":true,\"username\":" + jsonText(found->username)
                           + ",\"name\":" + jsonText(found->name) + ",\"steps\":" + to_string(steps) + "}";
            } else {
                searchJson = "{\"found\":false,\"username\":" + jsonText(searchUser) + ",\"steps\":" + to_string(steps) + "}";
            }
        }

        const int MAX_REPORT = 50;
        int idx[MAX_REPORT], bookings[MAX_REPORT];
        int rn = count > MAX_REPORT ? MAX_REPORT : count;
        for (int i = 0; i < rn; i++) {
            idx[i] = i;
            bookings[i] = tickets.countByTrain(trains[i].id);
        }
        for (int i = 1; i < rn; i++) {
            int kb = bookings[i], ki = idx[i], j = i - 1;
            while (j >= 0 && bookings[j] < kb) {
                bookings[j + 1] = bookings[j];
                idx[j + 1] = idx[j];
                j--;
            }
            bookings[j + 1] = kb;
            idx[j + 1] = ki;
        }
        string reportJson = "[";
        for (int i = 0; i < rn; i++) {
            int t = idx[i];
            int confirmed = tickets.countConfirmedByTrain(trains[t].id);
            if (i > 0) reportJson += ",";
            reportJson += "{\"trainId\":" + to_string(trains[t].id)
                        + ",\"name\":" + jsonText(trains[t].name)
                        + ",\"total\":" + to_string(bookings[i])
                        + ",\"confirmed\":" + to_string(confirmed)
                        + ",\"waiting\":" + to_string(bookings[i] - confirmed) + "}";
        }
        reportJson += "]";

        string answer = "{\"ok\":true,\"tickets\":" + ticketsJson
                      + ",\"waitingLists\":" + waitJson
                      + ",\"hashBuckets\":" + hashJson
                      + ",\"passengers\":" + paxJson
                      + ",\"tree\":{\"height\":" + to_string(users.tree.height(users.tree.root))
                      + ",\"count\":" + to_string(users.tree.countNodes(users.tree.root))
                      + ",\"inorder\":" + inArr + ",\"preorder\":" + preArr + ",\"postorder\":" + postArr + "}"
                      + ",\"userSearch\":" + searchJson
                      + ",\"mostBooked\":" + reportJson + "}";
        res.set_content(answer, "application/json");
    });

    // admin: add train
    server.Post("/api/admin/trains/add", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        if (count >= maxTrains) {
            res.set_content("{\"ok\":false,\"message\":\"Maximum train limit reached\"}", "application/json");
            return;
        }
        string name = req.get_param_value("name");
        string source = req.get_param_value("source");
        string destination = req.get_param_value("destination");
        int departure = parseIntSafe(req.get_param_value("departure"), -1);
        int seats = parseIntSafe(req.get_param_value("seats"), -1);

        if (name == "" || hasBar(name)) {
            res.set_content("{\"ok\":false,\"message\":\"Invalid train name\"}", "application/json");
            return;
        }
        int a = railMap.findStation(source);
        int b = railMap.findStation(destination);
        if (a == -1 || b == -1 || a == b) {
            res.set_content("{\"ok\":false,\"message\":\"Choose two valid different stations\"}", "application/json");
            return;
        }
        if (departure < 0 || departure > 2359 || departure % 100 > 59) {
            res.set_content("{\"ok\":false,\"message\":\"Departure must be HHMM (e.g. 1430)\"}", "application/json");
            return;
        }
        if (seats < 1 || seats > SEAT_ROWS * SEAT_COLS) {
            res.set_content("{\"ok\":false,\"message\":\"Seats must be between 1 and 100\"}", "application/json");
            return;
        }
        int previous[MAX_STATIONS];
        int km = railMap.dfsShortest(a, b, previous);
        if (km == -1) {
            res.set_content("{\"ok\":false,\"message\":\"No track route connects those stations\"}", "application/json");
            return;
        }
        int newId = 1;
        while (linearSearch(trains, count, newId) != -1) newId++;
        trains[count++] = {newId, name, source, destination, departure, km * RATE_PER_KM, seats};
        saveTrains(trains, count);
        res.set_content("{\"ok\":true,\"message\":\"Added train " + name + " (ID " + to_string(newId) + ")\"}", "application/json");
    });

    // admin: remove train
    server.Post("/api/admin/trains/remove", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        int id = parseIntSafe(req.get_param_value("id"), -1);
        int pos = linearSearch(trains, count, id);
        if (pos == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Train not found\"}", "application/json");
            return;
        }
        if (tickets.countByTrain(id) > 0) {
            res.set_content("{\"ok\":false,\"message\":\"Train still has tickets. Cancel them first.\"}", "application/json");
            return;
        }
        for (int i = pos; i < count - 1; i++) trains[i] = trains[i + 1];
        count--;
        saveTrains(trains, count);
        res.set_content("{\"ok\":true,\"message\":\"Train removed\"}", "application/json");
    });

    // admin: add station
    server.Post("/api/admin/stations/add", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        string name = req.get_param_value("name");
        if (name == "" || hasBar(name) || name.find(' ') != string::npos) {
            res.set_content("{\"ok\":false,\"message\":\"Station name must be one word without |\"}", "application/json");
            return;
        }
        if (railMap.findStation(name) != -1) {
            res.set_content("{\"ok\":false,\"message\":\"Station already exists\"}", "application/json");
            return;
        }
        if (railMap.addStation(name) == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Station limit reached\"}", "application/json");
            return;
        }
        saveStations(railMap);
        res.set_content("{\"ok\":true,\"message\":\"Station added. Connect it with a track.\"}", "application/json");
    });

    // admin: add or update track
    server.Post("/api/admin/tracks/save", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        string from = req.get_param_value("from");
        string to = req.get_param_value("to");
        int km = parseIntSafe(req.get_param_value("km"), -1);
        int a = railMap.findStation(from);
        int b = railMap.findStation(to);
        if (a == -1 || b == -1 || a == b || km < 1 || km > 5000) {
            res.set_content("{\"ok\":false,\"message\":\"Choose two different stations and distance 1..5000 km\"}", "application/json");
            return;
        }
        bool existed = (railMap.graph[a][b] != 0);
        railMap.addTrack(a, b, km);
        updateFares(trains, count, railMap);
        saveStations(railMap);
        saveTrains(trains, count);
        res.set_content("{\"ok\":true,\"message\":\"" + string(existed ? "Track updated" : "Track added") + " and fares recalculated\"}", "application/json");
    });

    // admin: remove station
    server.Post("/api/admin/stations/remove", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        string name = req.get_param_value("name");
        int index = railMap.findStation(name);
        if (index == -1) {
            res.set_content("{\"ok\":false,\"message\":\"Station not found\"}", "application/json");
            return;
        }
        for (int i = 0; i < count; i++) {
            if (trains[i].source == name || trains[i].destination == name) {
                res.set_content("{\"ok\":false,\"message\":\"Train " + trains[i].name + " uses this station\"}", "application/json");
                return;
            }
        }
        StationGraph backup = railMap;
        railMap.removeStation(index);
        for (int i = 0; i < count; i++) {
            int a = railMap.findStation(trains[i].source);
            int b = railMap.findStation(trains[i].destination);
            int previous[MAX_STATIONS];
            if (a == -1 || b == -1 || railMap.dfsShortest(a, b, previous) == -1) {
                railMap = backup;
                res.set_content("{\"ok\":false,\"message\":\"Cannot remove: train " + trains[i].name + " would have no route\"}", "application/json");
                return;
            }
        }
        updateFares(trains, count, railMap);
        saveStations(railMap);
        saveTrains(trains, count);
        res.set_content("{\"ok\":true,\"message\":\"Station removed\"}", "application/json");
    });

    // admin: delete passenger
    server.Post("/api/admin/passengers/delete", [&](const httplib::Request &req, httplib::Response &res) {
        lock_guard<mutex> lock(appLock);
        User* me = authUser(req);
        if (me == NULL || me->role != "ADMIN") {
            res.set_content("{\"ok\":false,\"message\":\"Admin access required\"}", "application/json");
            return;
        }
        string username = req.get_param_value("username");
        User* u = users.search(username);
        if (u == NULL || u->role != "PASSENGER") {
            res.set_content("{\"ok\":false,\"message\":\"Passenger not found\"}", "application/json");
            return;
        }
        if (tickets.countByOwner(username) > 0) {
            res.set_content("{\"ok\":false,\"message\":\"Passenger still has tickets. Cancel them first.\"}", "application/json");
            return;
        }
        users.remove(username);
        saveUsers(users);
        res.set_content("{\"ok\":true,\"message\":\"Passenger deleted\"}", "application/json");
    });

    cout << "Web server started. Open http://localhost:8080 in your browser." << endl;
    cout << "Press Ctrl + C in this window to stop it." << endl;
    if (server.listen("127.0.0.1", 8080) == false) {
        cout << "Could not start the server. Is port 8080 already in use?" << endl;
    }
}

#endif

int main(int argc, char* argv[]) {
    const int MAX = 20;
    Train trains[MAX];
    int count = 0;
    TicketList tickets;
    int nextPnr = 1001;
    WaitingQueue waitQueues[MAX + 1];   // indexed by train id (ids start from 1)
    UndoStack undoStack;
    UserMap users;

    // load saved data; if there is no trains file yet, start with these 4 trains
    count = loadTrains(trains, MAX);
    if (count == 0) {
        trains[count++] = {1, "Green Line", "Karachi", "Rawalpindi", 600, 3600, 3};
        trains[count++] = {2, "Tezgam", "Karachi", "Peshawar", 1830, 4500, 2};
        trains[count++] = {3, "Awam Express", "Lahore", "Peshawar", 915, 1800, 1};
        trains[count++] = {4, "Shalimar", "Multan", "Lahore", 745, 1000, 4};
        saveTrains(trains, count);
    }
    loadTickets(tickets, waitQueues, nextPnr);
    loadUsers(users);

    // load the stations and tracks (or create the default ones), then calculate the fares
    StationGraph railMap;
    loadStations(railMap);
    updateFares(trains, count, railMap);
    saveTrains(trains, count);

    // the admin account is built into the program
    User admin;
    admin.name = "System Admin";
    admin.username = "admin";
    admin.password = hashPassword("admin123");
    admin.role = "ADMIN";
    users.insert(admin);

#ifdef WEB_SERVER
    // web build starts the web server by default (pass "console" for the text menu)
    if (argc == 1 || string(argv[1]) == "web") {
        runWebServer(trains, count, MAX, tickets, waitQueues, undoStack, users, railMap, nextPnr);
        return 0;
    }
#else
    // "railway web" starts the web server instead of the console menu
    if (argc > 1 && string(argv[1]) == "web") {
        cout << "This build has no web server. Build it with -DWEB_SERVER." << endl;
        return 0;
    }
#endif

    int choice = -1;
    while (choice != 0) {
        cout << endl;
        cout << "===== Railway Reservation System =====" << endl;
        cout << "1. Register" << endl;
        cout << "2. Login" << endl;
        cout << "0. Exit" << endl;
        cout << "Enter your choice: ";
        choice = readNumber();

        if (choice == 1) {
            registerUser(users);
        } else if (choice == 2) {
            User* me = loginUser(users);
            if (me != NULL) {
                // show the messages that were waiting for this user
                notifications.deliver(me->username);
                // undo history belongs to one login, so start with an empty stack
                while (!undoStack.isEmpty()) {
                    undoStack.pop();
                }
                // check the role and show the right menu
                if (me->role == "ADMIN") {
                    adminMenu(trains, count, MAX, tickets, waitQueues, undoStack, users, railMap);
                } else {
                    passengerMenu(me, trains, count, tickets, waitQueues, undoStack, nextPnr, railMap);
                }
            }
        } else if (choice == 0) {
            cout << "Goodbye" << endl;
        } else {
            cout << "Invalid choice, try again" << endl;
        }
    }
    return 0;
}