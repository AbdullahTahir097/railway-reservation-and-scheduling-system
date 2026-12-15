# Safar: Railway Reservation and Scheduling System

A railway booking system made in C++ for the **CS-222 Data Structures & Algorithms** semester project at Ghulam Ishaq Khan Institute (GIKI). It runs in two ways from the same code: as a **console program** and as a **website** (Safar) served by the C++ program itself.

- **Language:** C++ (all logic in `src/main.cpp`), plus HTML, CSS and JavaScript for the website

Passengers search trains, book tickets with a seat map, join waiting lists and find routes between stations. An admin manages trains, stations, tracks and passengers. Everything is built on the data structures from the course.

---

## Users and what they can do

### Passenger
- Register and login (passwords are saved as hash numbers, not as text)
- View trains, sort them by departure time or fare, search by route, find a train by its id
- Book a ticket: choose Economy or Business, pick a seat from the seat map, get a PNR number
- Join the waiting list when a train is full, and get a message when the ticket is confirmed
- View own tickets (also sorted by fare), find a ticket by PNR, cancel own ticket, undo the last booking
- Find a route between two stations (fewest stops or shortest distance) with the distance and fare
- View a train's route (next / previous station) and the next departing trains after a time
- View or remove recent route searches, view the seat map of any train

### Admin
- Fixed account built into the program: username `admin`, password `admin123`
- Add or remove trains, stations and tracks
- View all tickets, waiting lists, the PNR hash table and the most booked trains report
- View passengers in sorted order, search a passenger, see the tree traversals
- Cancel any ticket and delete a passenger account

---

## How to run

You need a C++ compiler (g++). Always open the terminal in the **main folder of the repo** (not inside `src`), because the program reads and writes the `data` folder and serves the `ui` folder from there.

### Console version
```
g++ src/main.cpp -o railway
.\railway
```
On Linux or Mac use `./railway` for the second command. This build does not need `httplib.h`.

### Website version
The website needs `src/httplib.h` (included in this repo). Build and run:
```
g++ -std=c++17 -DWEB_SERVER src/main.cpp -o railway_web -lws2_32 -lwsock32 -pthread
.\railway_web
```
Then open **http://localhost:8080** in a browser. On Linux or Mac, build with `g++ -std=c++17 -DWEB_SERVER src/main.cpp -o railway_web -pthread`.

Running `railway_web console` starts the console menu from the web build instead. Press Ctrl + C to stop the server.

### Notes
- The `data` folder must exist. The program creates the train, station and track files itself on the first run.
- To start again from nothing, delete the `.txt` files inside `data`.
- Passenger accounts are created with Register (console) or Create account (website).

---

## Data structures and algorithms used

| Concept | Where it is used |
|---|---|
| Arrays | Train list, seat map (2D array), station graph matrix (2D array), report arrays |
| Bubble sort | Sorting trains by departure time or fare |
| Insertion sort | A passenger's own tickets by fare, most booked trains report |
| Merge sort (recursion) | All tickets sorted by fare (admin) |
| Linear search | Finding a train by id, searching trains by route |
| Binary search | Finding a train by id on a sorted copy of the array |
| Singly linked list | All tickets (`TicketList`) |
| Doubly linked list | The stations of a train's route, move next / previous |
| Circular linked list | Daily departures, goes back to the first train after the last one |
| Stack (linked list) | Undo history of bookings |
| Stack (array) | Recent route searches |
| Queue (linked list) | Waiting list of each train |
| Queue (array, circular) | Messages for passengers; BFS also uses an array queue |
| Recursion | Tree insert, search, delete and traversals, merge sort, DFS, printing routes |
| Binary search tree | Passenger records sorted by username (inorder, preorder, postorder) |
| Graph (adjacency matrix) | Stations and tracks with distances in km |
| BFS | Route with the fewest stops |
| DFS | Route with the shortest distance (tries every route and keeps the shortest), used to calculate fares |
| Open hashing (chaining) | Tickets by PNR number |
| Closed hashing, double hashing | Users by username |
| Closed hashing, quadratic probing | Station names |
| Closed hashing, linear probing | Login sessions of the website |
| Password hashing | Passwords are saved as a hash number |
| File handling | Users, trains, tickets, stations and tracks are saved and loaded |
| Classes with nodes | `Ticket`, `QueueNode`, `StackNode`, `HashNode`, `PassengerNode`, `RouteNode`, `DepartureNode` |

### Time complexity (approximate)

| Operation | Complexity |
|---|---|
| Find ticket by PNR (hash table) | O(1) average |
| Find user, station or session (closed hashing) | O(1) average |
| Linear search / binary search | O(n) / O(log n) |
| Bubble sort / insertion sort | O(n²) |
| Merge sort | O(n log n) |
| Queue and stack push / pop | O(1) |
| BST insert, search, delete | O(log n) average, O(n) worst |
| BFS (matrix) | O(V²) |
| DFS shortest route | O(V!) worst case, fast for the small railway map (up to 20 stations) |

---

## How the website works

The website is a normal web page (HTML, CSS and JavaScript). It has no data of its own. When you click something, the page sends a request to the C++ program, which runs the same classes as the console version and sends back the answer as JSON text.

- The C++ program is a small web server (`cpp-httplib`, a single header file) with 25 routes, for example `/api/login`, `/api/trains`, `/api/book` and `/api/route`.
- Every login gets a random token. The tokens are kept in a hash table with linear probing, and every private route checks the token and the role (passenger or admin).
- Each login has its own undo stack and recent searches.
- The server only listens on your own computer (`127.0.0.1`).

---

## Project structure

```
src/main.cpp        all the C++ code (console version and web server)
src/httplib.h       cpp-httplib v0.18.7, the web server library (single header, MIT license)
ui/index.html       the website page
ui/app.js           the website's JavaScript (calls the C++ routes)
ui/styles.css       the website's styles
ui/hero3d.js        the 3D scene on the home page
ui/three.module.min.js   the Three.js library (third-party, MIT license)
data/               saved data (users, trains, tickets, stations, tracks)
README.md           this file
```

---

## Limits and known limitations

- Limits: 150 users, 20 stations, 20 trains, 100 seats per train, 80 logins at the same time on the website.
- Passwords use a simple hash function without a salt. A real system would use a slow, salted algorithm such as bcrypt.
- Login tokens come from `rand()`, which is fine for a course project but not secure enough for a real system.
- DFS tries every route, so it would be too slow on a very large map (Dijkstra would be better, but it was not part of the course).
- Messages waiting for passengers are kept in memory only, so they are lost when the program is closed.
- Station names must be one word, and no input can contain the `|` character because it separates fields in the files.
- The server handles one request at a time and uses plain HTTP on localhost.