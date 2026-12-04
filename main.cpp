
#include <iostream>
#include <string>
#include "DataStructures.h"
#include "Campus.h"
#include "Simulator.h"

using namespace std;

const string MAP_FILE = "campus_map.txt";
const string CONN_FILE = "connections.txt";
const string OUTBREAK_FILE = "outbreak_log.txt";
const string REPORT_FILE = "evacuation_report.txt";

static bool readLine(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    out = trim(out);
    return true;
}

static int readInt(const string& prompt, int def, int lo, int hi) {
    string s;
    while (true) {
        // Keep asking until the player gives a valid whole number.
        if (!readLine(prompt + " [default " + intToStr(def) + "]: ", s)) return def;
        if (s.empty()) return def;
        if (isNumber(s)) {
            int v = atoi(s.c_str());
            if (v >= lo && v <= hi) return v;
        }
        cout << "  Please enter a whole number from " << lo << " to " << hi << ".\n";
    }
}

static int askLocation(const Campus& campus, const string& prompt) {
    string s;
    if (!readLine(prompt, s)) return -1;
    int idx = campus.indexOf(toUpper(s));
    if (idx < 0) cout << "  Unknown location code '" << s << "'.\n";
    return idx;
}

static void listRooms(const Campus& campus) {
    cout << "Rooms: ";
    int shown = 0;
    for (int i = 0; i < campus.nodeCount(); i++) {
        const Node& n = campus.node(i);
        if (n.type != NODE_ROOM) continue;
        cout << n.code << " (" << n.value << ")  ";
        if (++shown % 6 == 0) cout << "\n       ";
    }
    cout << "\nHalls/stairs/exits can also be used as the outbreak origin.\n";
}

static void showRoute(const Campus& campus) {
    int src = askLocation(campus, "Start location code: ");
    if (src < 0) return;
    if (campus.isOverrun(src)) { cout << "That location is overrun.\n"; return; }
    if (!campus.canReachExit(src)) { cout << "BFS says " << campus.node(src).name << " is CUT OFF from every exit.\n"; return; }
    int n = campus.nodeCount();
    int* dist = new int[n];
    int* prev = new int[n];
    campus.dijkstra(src, dist, prev);
    int best = -1;
    for (int i = 0; i < n; i++)
        if (campus.node(i).type == NODE_EXIT && dist[i] < INF && (best == -1 || dist[i] < dist[best])) best = i;
    if (best == -1) {
        cout << "No safe route exists right now.\n";
    } else {
        LinkedList<int> path = campus.buildPath(prev, src, best);
        cout << "Fastest safe route (" << dist[best] << " min) to " << campus.node(best).name << ":\n  ";
        bool first = true;
        for (LinkedList<int>::Iterator it = path.begin(); it.valid(); it.next()) {
            if (!first) cout << " -> ";
            cout << campus.node(it.value()).code;
            first = false;
        }
        cout << "\n";
    }
    delete[] dist;
    delete[] prev;
}

static void checkCutOff(const Campus& campus) {
    string s;
    if (!readLine("Location code, or ALL for every room: ", s)) return;
    s = toUpper(s);
    if (s == "ALL") {
        int cut = 0;
        for (int i = 0; i < campus.nodeCount(); i++) {
            if (campus.node(i).type != NODE_ROOM) continue;
            if (!campus.canReachExit(i)) { cout << "  CUT OFF: " << campus.node(i).code << " " << campus.node(i).name << "\n"; cut++; }
        }
        if (cut == 0) cout << "  Every room can still reach an exit.\n";
        return;
    }
    int idx = campus.indexOf(s);
    if (idx < 0) { cout << "  Unknown location code.\n"; return; }
    cout << (campus.canReachExit(idx) ? "  Reachable: this location still has a way out.\n"
                                      : "  CUT OFF: no open route to any exit.\n");
}

static void runSimulation(Campus& campus, Simulator& sim) {
    // Show the available starting points before asking the player to pick one.
    listRooms(campus);
    int origin = -1;
    while (origin < 0) {
        string s;
        if (!readLine("Outbreak origin (location code, blank to cancel): ", s)) return;
        if (s.empty()) return;
        origin = campus.indexOf(toUpper(s));
        if (origin < 0) cout << "  Unknown location code.\n";
    }
    int interval = readInt("Outbreak spreads one hop every N minutes", 4, 1, 20);
    int teams = readInt("Rescue teams that can be sent per minute", 3, 1, 20);

    sim.run(origin, interval, teams);
    cout << "\n--- Timeline ---\n";
    sim.printTimeline(cout);
    cout << "\n--- Result ---\n";
    sim.printSummary(cout);
    cout << "\n";
    sim.printExitLog(cout);

    if (!sim.writeOutbreakLog(OUTBREAK_FILE)) cout << "Could not write " << OUTBREAK_FILE << "\n";
    if (!sim.writeReport(REPORT_FILE)) cout << "Could not write " << REPORT_FILE << "\n";
    else cout << "\nSaved " << OUTBREAK_FILE << " and " << REPORT_FILE << ".\n";
}

static void viewLog(const Simulator& sim) {
    cout << "Sort rooms by: 1) time to clear (longest first)  2) people lost  3) route time (fastest first)  4) room code\n";
    int mode = readInt("Choice", 1, 1, 4);
    sim.printRoomLog(cout, mode);
    cout << "\n";
    sim.printExitLog(cout);
}

static bool reload(Campus& campus) {
    string err;
    if (!campus.loadFromFiles(MAP_FILE, CONN_FILE, err)) {
        cout << "Load failed: " << err << "\n";
        return false;
    }
    cout << "Loaded " << campus.nodeCount() << " locations from " << MAP_FILE << " and " << CONN_FILE << ".\n";
    return true;
}

static void menu() {
    cout << "\n=========== ZERO: Zombie Emergency Route Optimizer ===========\n"
         << " 1. Show campus map              6. Run outbreak simulation\n"
         << " 2. Fastest safe route (Dijkstra) 7. View evacuation log (sorted)\n"
         << " 3. Is a room cut off? (BFS)      8. Search log by room\n"
         << " 4. Barricade a corridor          9. Compare runs\n"
         << " 5. Reload campus from files     0. Exit\n";
}

int main() {
    Campus campus;
    Simulator sim(campus);
    // The simulation needs these two files before it can build the campus graph.
    if (!reload(campus)) {
        cout << "Place " << MAP_FILE << " and " << CONN_FILE << " next to the program and try again.\n";
        return 1;
    }

    string choice;
    while (true) {
        menu();
        if (!readLine("Choice: ", choice)) break;
        if (choice == "0") break;
        else if (choice == "1") campus.print(cout);
        else if (choice == "2") showRoute(campus);
        else if (choice == "3") checkCutOff(campus);
        else if (choice == "4") {
            int a = askLocation(campus, "First end of corridor: ");
            if (a < 0) continue;
            int b = askLocation(campus, "Second end of corridor: ");
            if (b < 0) continue;
            cout << (campus.blockCorridor(a, b) ? "Corridor barricaded (blocks people and the outbreak).\n"
                                                : "Those two places are not directly connected.\n");
        }
        else if (choice == "5") reload(campus);
        else if (choice == "6") runSimulation(campus, sim);
        else if (choice == "7") viewLog(sim);
        else if (choice == "8") {
            string code;
            if (readLine("Room code: ", code)) sim.searchRoom(toUpper(code), cout);
        }
        else if (choice == "9") sim.printHistory(cout);
        else cout << "Please pick a number from the menu.\n";
    }
    cout << "Stay safe.\n";
    return 0;
}
