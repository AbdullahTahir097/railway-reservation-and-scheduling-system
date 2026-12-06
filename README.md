# Railway Reservation and Scheduling System

A console application made in C++ for the **CS-222 Data Structures & Algorithms** semester project at Ghulam Ishaq Khan Institute (GIKI).

- **Student:** Abdullah Tahir (Reg # 2025050), BS Software Engineering
- **Instructor:** Said Nabi
- **Language:** C++ (single file, `src/main.cpp`)

The system lets passengers search trains, book tickets with seat selection, join waiting lists and find routes between stations. An admin manages trains, stations, tracks and passengers. Every part of the program is built on a data structure from the course.

---

## Users and what they can do

### Passenger
- Register and login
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
- View all tickets, waiting lists, the PNR hash map and the most booked trains report
- View passengers in sorted order, search a passenger, see the tree traversals
- Cancel any ticket and delete a passenger account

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
| Recursion | Tree insert, search, delete and traversals, merge sort, printing routes |
| Binary search tree | Passenger records sorted by username (inorder, preorder, postorder) |
| Graph (adjacency matrix) | Stations and tracks with distances in km |
| BFS | Route with the fewest stops |
| Dijkstra | Route with the shortest distance, used to calculate fares |
| Hash map (chaining) | Tickets by PNR number, users by username |
| File handling | Users, trains, tickets, stations and tracks are saved and loaded |
| Classes with nodes | `Ticket`, `QueueNode`, `StackNode`, `HashNode`, `PassengerNode`, `RouteNode`, `DepartureNode`, `UserNode` |

### Time complexity (approximate)

| Operation | Complexity |
|---|---|
| Find ticket by PNR (hash map) | O(1) average |
| Linear search / binary search | O(n) / O(log n) |
| Bubble sort / insertion sort | O(n²) |
| Merge sort | O(n log n) |
| Queue and stack push / pop | O(1) |
| BST insert, search, delete | O(log n) average, O(n) worst |
| BFS and Dijkstra (matrix) | O(V²) |

---

## How to run

You need a C++ compiler (g++). Open a terminal in the **main folder of this repo** (not inside `src`) and run:

```
g++ src/main.cpp -o railway
.\railway
```

On Linux or Mac use `./railway` for the second command.

Notes:
- Always run it from the main folder, because the program reads and writes the `data` folder.
- The `data` folder must exist. On the first run the program creates the train, station and track files itself.
- To start again from nothing, delete the `.txt` files inside `data`.
- Passenger accounts are created with the Register option on the front screen.

---

## Project structure

```
src/main.cpp      all the C++ code
data/             saved data (users, trains, tickets, stations, tracks)
ui/               design mockup of a web interface (not connected to the C++ code yet)
railway_ui.html   the same mockup file
README.md         this file
```

---

## Known limitations

- Passwords are saved as plain text in `data/users.txt` (a real system would store a hashed password).
- Messages waiting for passengers are kept in memory only, so they are lost when the program is closed.
- The web interface in `ui/` is only a design mockup. The real program runs in the console.
- Station names must be one word, and no input can contain the `|` character because it separates fields in the files.
- The program was tested with the default railway network and small amounts of data.