// Simulator.h - outbreak, evacuation, logs, and text reports.
// One tick represents one minute.

#ifndef SIMULATOR_H
#define SIMULATOR_H

#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include "DataStructures.h"
#include "Campus.h"

using namespace std;

const int MAX_MINUTES = 400;

enum GroupStatus { G_WAITING, G_MOVING, G_QUEUED, G_TRAPPED, G_DONE };

struct Group {                                   // everyone starting in one room
    int room, count, saved, lost;
    GroupStatus status;
    int current, travelLeft;
    LinkedList<int> path;                        // remaining nodes, front = next stop
    int dispatchMinute, finishMinute, exitNode, routeMinutes, reroutes;
    Group() : room(-1), count(0), saved(0), lost(0), status(G_WAITING), current(-1),
              travelLeft(0), dispatchMinute(-1), finishMinute(-1), exitNode(-1),
              routeMinutes(-1), reroutes(0) {}
};

struct QueueEntry {
    int group, count;
    QueueEntry() : group(-1), count(0) {}
};

struct ExitState {
    int node, capacity;
    Queue<QueueEntry> q;                         // the line at the gate
    int waiting, peak, through;
    bool closed;
    int overrunMinute;
    ExitState() : node(-1), capacity(1), waiting(0), peak(0), through(0), closed(false), overrunMinute(-1) {}
};

struct Request {                                 // entry in the rescue heap
    int group, urgency;
    Request() : group(-1), urgency(0) {}
};
inline bool moreUrgent(const Request& a, const Request& b) {
    if (a.urgency != b.urgency) return a.urgency > b.urgency;
    return a.group < b.group;
}

// log record types
struct RoomRecord {
    string code, name, exitCode, outcome;
    int occupants, saved, lost, trapped;
    int dispatchMinute, clearMinute, routeMinutes, reroutes;
    RoomRecord() : occupants(0), saved(0), lost(0), trapped(0), dispatchMinute(-1),
                   clearMinute(-1), routeMinutes(-1), reroutes(0) {}
};
struct ExitRecord {
    string code, name;
    int capacity, through, peak, overrunMinute;
    ExitRecord() : capacity(0), through(0), peak(0), overrunMinute(-1) {}
};
struct OutbreakEvent {
    int minute;
    string code, name, type, note;
    OutbreakEvent() : minute(0) {}
};
struct RunSummary {
    int run, interval, teams, total, saved, lost, trapped, duration, reroutes, peakQueue;
    string origin;
    RunSummary() : run(0), interval(0), teams(0), total(0), saved(0), lost(0),
                   trapped(0), duration(0), reroutes(0), peakQueue(0) {}
};

// comparators 
inline bool roomByClearDesc(const RoomRecord& a, const RoomRecord& b) {
    if (a.clearMinute < 0 && b.clearMinute < 0) return a.code < b.code;
    if (a.clearMinute < 0) return false;
    if (b.clearMinute < 0) return true;
    if (a.clearMinute != b.clearMinute) return a.clearMinute > b.clearMinute;
    return a.code < b.code;
}
inline bool roomByLostDesc(const RoomRecord& a, const RoomRecord& b) {
    if (a.lost != b.lost) return a.lost > b.lost;
    return a.code < b.code;
}
inline bool roomByRouteAsc(const RoomRecord& a, const RoomRecord& b) {
    if (a.routeMinutes < 0 && b.routeMinutes < 0) return a.code < b.code;
    if (a.routeMinutes < 0) return false;
    if (b.routeMinutes < 0) return true;
    if (a.routeMinutes != b.routeMinutes) return a.routeMinutes < b.routeMinutes;
    return a.code < b.code;
}
inline bool roomByCode(const RoomRecord& a, const RoomRecord& b) { return a.code < b.code; }
inline bool exitByPeakDesc(const ExitRecord& a, const ExitRecord& b) {
    if (a.peak != b.peak) return a.peak > b.peak;
    return a.code < b.code;
}
inline int compareRoomToCode(const RoomRecord& r, const string& key) {
    if (r.code < key) return -1;
    if (r.code > key) return 1;
    return 0;
}

//  Simulator 
class Simulator {
private:
    Campus& campus;
    DynArray<Group> groups;
    DynArray<ExitState> exits;
    DynArray<int> exitOf;                        // node index -> exits[] index or -1
    DynArray<RoomRecord> roomLog;
    DynArray<ExitRecord> exitLog;
    DynArray<OutbreakEvent> events;
    DynArray<string> trace;
    LinkedList<RunSummary> history;
    RunSummary lastRun;
    int runCounter;
    bool hasRun;

    // small helpers 
    void note(int minute, const string& text) {
        trace.push("Min " + intToStr(minute) + ": " + text);
    }
    static int urgency(int people, int hops) {
        int proximity = 0;
        if (hops < INF) { proximity = 30 - hops * 5; if (proximity < 0) proximity = 0; }
        return people * 2 + proximity;
    }
    const string& nameOf(int node) const { return campus.node(node).name; }
    const string& codeOf(int node) const { return campus.node(node).code; }

    void checkDone(Group& g, int minute) {
        if (g.status != G_DONE && g.saved + g.lost == g.count) {
            g.status = G_DONE;
            g.finishMinute = minute;
            if (g.saved == g.count)
                note(minute, nameOf(g.room) + " fully evacuated (" + intToStr(g.saved) + " people).");
        }
    }

    // Pick the exit with the lowest (travel time + estimated queue delay).
    bool chooseRoute(int from, LinkedList<int>& pathOut, int& minutesOut, int& exitNodeOut) {
        int n = campus.nodeCount();
        int* dist = new int[n];
        int* prev = new int[n];
        campus.dijkstra(from, dist, prev);
        int best = -1, bestScore = INF;
        for (int e = 0; e < exits.size(); e++) {
            if (exits[e].closed) continue;
            int d = dist[exits[e].node];
            if (d >= INF) continue;
            int score = d + exits[e].waiting / exits[e].capacity;
            if (score < bestScore) { bestScore = score; best = e; }
        }
        bool ok = (best != -1);
        if (ok) {
            exitNodeOut = exits[best].node;
            minutesOut = dist[exitNodeOut];
            pathOut = campus.buildPath(prev, from, exitNodeOut);
        }
        delete[] dist;
        delete[] prev;
        return ok;
    }

    void beginWalking(Group& g, LinkedList<int>& path) {
        int skip;
        path.popFront(skip);                     // drop the starting node
        g.path = path;
        g.travelLeft = campus.edgeMinutes(g.current, g.path.front());
        g.status = G_MOVING;
    }

    bool pathStillValid(const Group& g) const {
        int prev = g.current;
        for (LinkedList<int>::Iterator it = g.path.begin(); it.valid(); it.next()) {
            int nd = it.value();
            if (campus.isOverrun(nd) || campus.edgeBlocked(prev, nd)) return false;
            prev = nd;
        }
        return true;
    }

    // tick steps
    void applyLosses(int minute) {
        for (int i = 0; i < groups.size(); i++) {
            Group& g = groups[i];
            if (g.status == G_WAITING || g.status == G_MOVING || g.status == G_TRAPPED) {
                if (campus.isOverrun(g.current)) {
                    int gone = g.count - g.saved - g.lost;
                    g.lost += gone;
                    note(minute, intToStr(gone) + " people overrun at " + nameOf(g.current) + ".");
                    g.status = G_DONE;
                    g.finishMinute = minute;
                }
            }
        }
        for (int e = 0; e < exits.size(); e++) {
            ExitState& es = exits[e];
            if (!es.closed && campus.isOverrun(es.node)) {
                es.closed = true;
                es.overrunMinute = minute;
                int lostHere = es.waiting;
                QueueEntry qe;
                while (es.q.dequeue(qe)) {
                    groups[qe.group].lost += qe.count;
                    checkDone(groups[qe.group], minute);
                }
                es.waiting = 0;
                note(minute, "EXIT " + nameOf(es.node) + " overrun!" +
                     (lostHere > 0 ? " " + intToStr(lostHere) + " people in its queue were lost." : ""));
            }
        }
    }

    void dispatch(int minute, int teams) {
        bool any = false;
        for (int i = 0; i < groups.size(); i++) if (groups[i].status == G_WAITING) any = true;
        if (!any) return;

        int n = campus.nodeCount();
        int* hops = new int[n];
        campus.threatHops(hops);

        PriorityQueue<Request> heap(moreUrgent);        // rebuilt every tick: threat moves
        for (int i = 0; i < groups.size(); i++) {
            if (groups[i].status != G_WAITING) continue;
            Request r;
            r.group = i;
            r.urgency = urgency(groups[i].count, hops[groups[i].room]);
            heap.push(r);
        }

        int sent = 0;
        Request r;
        while (sent < teams && heap.pop(r)) {
            Group& g = groups[r.group];
            g.dispatchMinute = minute;
            if (!campus.canReachExit(g.current)) {          // BFS check
                g.status = G_TRAPPED;
                note(minute, nameOf(g.room) + " is CUT OFF from every exit (" + intToStr(g.count) + " people trapped).");
                continue;
            }
            LinkedList<int> path;
            int mins = 0, exitNode = -1;
            if (!chooseRoute(g.current, path, mins, exitNode)) {
                g.status = G_TRAPPED;
                note(minute, nameOf(g.room) + " has no usable route (" + intToStr(g.count) + " people trapped).");
                continue;
            }
            g.routeMinutes = mins;
            g.exitNode = exitNode;
            beginWalking(g, path);
            sent++;
            note(minute, "Team sent to " + nameOf(g.room) + " (" + intToStr(g.count) +
                 " people, urgency " + intToStr(r.urgency) + ") -> " + nameOf(exitNode) +
                 ", " + intToStr(mins) + " min.");
        }
        delete[] hops;
    }

    void moveGroups(int minute) {
        for (int i = 0; i < groups.size(); i++) {
            Group& g = groups[i];
            if (g.status != G_MOVING) continue;

            if (!pathStillValid(g)) {                       // recalculate the route
                LinkedList<int> path;
                int mins = 0, exitNode = -1;
                if (chooseRoute(g.current, path, mins, exitNode)) {
                    beginWalking(g, path);
                    g.exitNode = exitNode;
                    g.reroutes++;
                    note(minute, "Route for " + nameOf(g.room) + " group recalculated at " +
                         nameOf(g.current) + " -> " + nameOf(exitNode) + ".");
                } else {
                    g.status = G_TRAPPED;
                    note(minute, "Group from " + nameOf(g.room) + " got cut off at " +
                         nameOf(g.current) + " (" + intToStr(g.count) + " people).");
                    continue;
                }
            }

            g.travelLeft--;
            if (g.travelLeft > 0) continue;

            int next;
            g.path.popFront(next);
            g.current = next;
            if (g.path.isEmpty()) {                          // reached an exit gate
                g.status = G_QUEUED;
                ExitState& es = exits[exitOf[next]];
                QueueEntry qe;
                qe.group = i;
                qe.count = g.count - g.saved - g.lost;
                es.q.enqueue(qe);
                es.waiting += qe.count;
                if (es.waiting > es.peak) es.peak = es.waiting;
            } else {
                g.travelLeft = campus.edgeMinutes(g.current, g.path.front());
            }
        }
    }

    void serveExits(int minute) {
        for (int e = 0; e < exits.size(); e++) {
            ExitState& es = exits[e];
            if (es.closed) continue;
            int budget = es.capacity;
            while (budget > 0 && !es.q.isEmpty()) {
                QueueEntry& front = es.q.frontRef();
                int take = (front.count < budget) ? front.count : budget;
                front.count -= take;
                groups[front.group].saved += take;
                es.waiting -= take;
                es.through += take;
                budget -= take;
                int gi = front.group;
                if (front.count == 0) { QueueEntry gone; es.q.dequeue(gone); }
                checkDone(groups[gi], minute);
            }
        }
    }

    bool hasActive() const {
        for (int i = 0; i < groups.size(); i++) {
            GroupStatus s = groups[i].status;
            if (s == G_WAITING || s == G_MOVING || s == G_QUEUED) return true;
        }
        return false;
    }

    // table printing
    static string cell(int v, const char* none = "-") {
        return v < 0 ? string(none) : intToStr(v);
    }

public:
    Simulator(Campus& c) : campus(c), runCounter(0), hasRun(false) {}

    bool hasResults() const { return hasRun; }
    int totalRuns() const { return runCounter; }

    // run 
    bool run(int origin, int interval, int teams) {
        if (origin < 0 || origin >= campus.nodeCount()) return false;
        campus.clearOutbreak();
        groups.clear(); exits.clear(); exitOf.clear();
        roomLog.clear(); exitLog.clear(); events.clear(); trace.clear();

        int n = campus.nodeCount();
        int totalPeople = 0;
        for (int i = 0; i < n; i++) {
            const Node& nd = campus.node(i);
            exitOf.push(-1);
            if (nd.type == NODE_ROOM && nd.value > 0) {
                Group g;
                g.room = i; g.current = i; g.count = nd.value;
                totalPeople += nd.value;
                groups.push(g);
            } else if (nd.type == NODE_EXIT) {
                ExitState es;
                es.node = i; es.capacity = nd.value;
                exitOf[i] = exits.size();
                exits.push(es);
            }
        }

        // minute 0: patient zero
        campus.overrun(origin, 0);
        OutbreakEvent ev;
        ev.minute = 0; ev.code = codeOf(origin); ev.name = nameOf(origin);
        ev.type = typeName(campus.node(origin).type); ev.note = "Outbreak starts here";
        events.push(ev);
        note(0, "OUTBREAK begins at " + nameOf(origin) + ".");

        int minute = 0;
        DynArray<int> newly, from;
        while (minute <= MAX_MINUTES) {
            if (minute > 0 && minute % interval == 0) {
                campus.spreadOnce(minute, newly, from);
                for (int k = 0; k < newly.size(); k++) {
                    OutbreakEvent e2;
                    e2.minute = minute;
                    e2.code = codeOf(newly[k]);
                    e2.name = nameOf(newly[k]);
                    e2.type = typeName(campus.node(newly[k]).type);
                    e2.note = "Spread from " + codeOf(from[k]);
                    events.push(e2);
                    note(minute, "Outbreak reaches " + nameOf(newly[k]) + ".");
                }
            }
            applyLosses(minute);
            dispatch(minute, teams);
            moveGroups(minute);
            serveExits(minute);
            if (!hasActive()) break;
            minute++;
        }
        buildResults(origin, interval, teams, totalPeople, minute);
        return true;
    }

private:
    void buildResults(int origin, int interval, int teams, int totalPeople, int duration) {
        RunSummary s;
        s.run = ++runCounter;
        s.origin = codeOf(origin);
        s.interval = interval; s.teams = teams; s.total = totalPeople; s.duration = duration;

        for (int i = 0; i < groups.size(); i++) {
            Group& g = groups[i];
            RoomRecord r;
            r.code = codeOf(g.room); r.name = nameOf(g.room);
            r.occupants = g.count; r.saved = g.saved; r.lost = g.lost;
            r.trapped = g.count - g.saved - g.lost;
            r.dispatchMinute = g.dispatchMinute;
            r.clearMinute = (g.status == G_DONE) ? g.finishMinute : -1;
            r.routeMinutes = g.routeMinutes;
            r.reroutes = g.reroutes;
            r.exitCode = (g.exitNode >= 0) ? codeOf(g.exitNode) : "-";
            if (g.saved == g.count) r.outcome = "Fully evacuated";
            else if (g.lost == g.count) r.outcome = (g.dispatchMinute < 0) ? "Overrun before rescue" : "Overrun";
            else if (r.trapped == g.count) r.outcome = "Cut off from exits";
            else r.outcome = "Partial: " + intToStr(g.saved) + " saved";
            roomLog.push(r);
            s.saved += r.saved; s.lost += r.lost; s.trapped += r.trapped; s.reroutes += g.reroutes;
        }
        for (int e = 0; e < exits.size(); e++) {
            ExitRecord x;
            x.code = codeOf(exits[e].node); x.name = nameOf(exits[e].node);
            x.capacity = exits[e].capacity; x.through = exits[e].through;
            x.peak = exits[e].peak; x.overrunMinute = exits[e].overrunMinute;
            exitLog.push(x);
            if (x.peak > s.peakQueue) s.peakQueue = x.peak;
        }
        lastRun = s;
        history.pushBack(s);
        hasRun = true;
    }

    // printable report pieces
    static void line(ostream& os, int w) { for (int i = 0; i < w; i++) os << '-'; os << "\n"; }

    void printRooms(ostream& os, const DynArray<RoomRecord>& v) const {
        os << left << setw(6) << "Code" << setw(26) << "Room"
           << right << setw(7) << "People" << setw(7) << "Saved"
           << setw(6) << "Lost" << setw(8) << "Cutoff"
           << setw(7) << "Sent@" << setw(8) << "Clear@"
           << setw(7) << "Route" << setw(8) << "Reroute"
           << "  " << left << setw(5) << "Exit" << "Outcome\n";
        line(os, 118);
        for (int i = 0; i < v.size(); i++) {
            const RoomRecord& r = v[i];
            os << left << setw(6) << r.code << setw(26) << r.name.substr(0, 25)
               << right << setw(7) << r.occupants << setw(7) << r.saved
               << setw(6) << r.lost << setw(8) << r.trapped
               << setw(7) << cell(r.dispatchMinute) << setw(8) << cell(r.clearMinute)
               << setw(7) << cell(r.routeMinutes) << setw(8) << r.reroutes
               << "  " << left << setw(5) << r.exitCode << r.outcome << "\n";
        }
    }

    void printExits(ostream& os, const DynArray<ExitRecord>& v) const {
        os << left << setw(6) << "Code" << setw(24) << "Exit"
           << right << setw(10) << "Cap/min" << setw(10) << "Through"
           << setw(12) << "Peak queue" << "  Status\n";
        line(os, 78);
        for (int i = 0; i < v.size(); i++) {
            const ExitRecord& x = v[i];
            os << left << setw(6) << x.code << setw(24) << x.name.substr(0, 23)
               << right << setw(10) << x.capacity << setw(10) << x.through
               << setw(12) << x.peak << "  "
               << (x.overrunMinute >= 0 ? "Overrun at minute " + intToStr(x.overrunMinute) : string("Open")) << "\n";
        }
    }

    void sortRooms(DynArray<RoomRecord>& v, int mode) const {
        if (mode == 1) mergeSort(v, roomByClearDesc);
        else if (mode == 2) mergeSort(v, roomByLostDesc);
        else if (mode == 3) mergeSort(v, roomByRouteAsc);
        else mergeSort(v, roomByCode);
    }

public:
    void printSummary(ostream& os) const {
        if (!hasRun) { os << "No simulation has been run yet.\n"; return; }
        const RunSummary& s = lastRun;
        int pct = s.total > 0 ? (s.saved * 100) / s.total : 0;
        os << "Run #" << s.run << "  origin " << s.origin << "  spread every " << s.interval
           << " min  rescue teams/min " << s.teams << "\n";
        os << "People: " << s.total << "   Saved: " << s.saved << " (" << pct << "%)   Lost: "
           << s.lost << "   Cut off: " << s.trapped << "\n";
        os << "Duration: " << s.duration << " min   Route recalculations: " << s.reroutes
           << "   Worst exit queue: " << s.peakQueue << " people\n";
    }

    void printTimeline(ostream& os) const {
        for (int i = 0; i < trace.size(); i++) os << "  " << trace[i] << "\n";
    }

    // mode: 1 clear time, 2 lost, 3 route time, 4 room code
    void printRoomLog(ostream& os, int mode) const {
        if (!hasRun) { os << "No simulation has been run yet.\n"; return; }
        DynArray<RoomRecord> copy = roomLog;
        sortRooms(copy, mode);
        printRooms(os, copy);
    }

    void printExitLog(ostream& os) const {
        if (!hasRun) { os << "No simulation has been run yet.\n"; return; }
        DynArray<ExitRecord> copy = exitLog;
        quickSort(copy, exitByPeakDesc);
        printExits(os, copy);
    }

    void printHistory(ostream& os) const {
        if (history.isEmpty()) { os << "No runs recorded yet.\n"; return; }
        os << left << setw(5) << "Run" << setw(8) << "Origin" << right
           << setw(8) << "Spread" << setw(7) << "Teams" << setw(8) << "People"
           << setw(7) << "Saved" << setw(6) << "Lost" << setw(8) << "Cutoff"
           << setw(8) << "Saved%" << setw(6) << "Mins" << setw(9) << "Reroutes"
           << setw(8) << "PeakQ" << "\n";
        line(os, 88);
        for (LinkedList<RunSummary>::Iterator it = history.begin(); it.valid(); it.next()) {
            const RunSummary& s = it.value();
            int pct = s.total > 0 ? (s.saved * 100) / s.total : 0;
            os << left << setw(5) << s.run << setw(8) << s.origin << right
               << setw(8) << s.interval << setw(7) << s.teams << setw(8) << s.total
               << setw(7) << s.saved << setw(6) << s.lost << setw(8) << s.trapped
               << setw(8) << pct << setw(6) << s.duration << setw(9) << s.reroutes
               << setw(8) << s.peakQueue << "\n";
        }
    }

    // Demonstrates both searches on the log. Binary search needs a sorted copy.
    void searchRoom(const string& code, ostream& os) const {
        if (!hasRun) { os << "No simulation has been run yet.\n"; return; }
        DynArray<RoomRecord> sorted = roomLog;
        mergeSort(sorted, roomByCode);
        int binSteps = 0, linSteps = 0;
        int bi = binarySearch(sorted, code, compareRoomToCode, binSteps);
        int li = linearSearch(roomLog, code, compareRoomToCode, linSteps);
        if (bi < 0) { os << "No log entry for room " << code << ".\n"; return; }
        const RoomRecord& r = sorted[bi];
        os << "Room " << r.code << " (" << r.name << "): " << r.outcome << "\n"
           << "  people " << r.occupants << ", saved " << r.saved << ", lost " << r.lost
           << ", cut off " << r.trapped << ", exit " << r.exitCode
           << ", route " << cell(r.routeMinutes) << " min, reroutes " << r.reroutes << "\n"
           << "  (binary search: " << binSteps << " comparisons on the sorted log; linear search: "
           << linSteps << " comparisons" << (li < 0 ? ", not found" : "") << ")\n";
    }

    // file output
    bool writeOutbreakLog(const string& path) const {
        ofstream out(path.c_str());
        if (!out) return false;
        out << "# ZERO outbreak log - run " << lastRun.run << "\n"
            << "# minute,code,name,type,note\n";
        for (int i = 0; i < events.size(); i++) {
            const OutbreakEvent& e = events[i];
            out << e.minute << "," << e.code << "," << e.name << "," << e.type << "," << e.note << "\n";
        }
        return true;
    }

    bool writeReport(const string& path) const {
        if (!hasRun) return false;
        ofstream out(path.c_str());
        if (!out) return false;
        out << "==================== ZERO - EVACUATION REPORT ====================\n";
        printSummary(out);
        out << "\n--- Rooms, sorted by time taken to clear (longest first) ---\n";
        printRoomLog(out, 1);
        out << "\n--- Exits, sorted by congestion (largest queue first) ---\n";
        printExitLog(out);
        out << "\n--- Fastest routes (shortest first) ---\n";
        DynArray<RoomRecord> fast = roomLog;
        mergeSort(fast, roomByRouteAsc);
        for (int i = 0; i < fast.size() && i < 5; i++)
            if (fast[i].routeMinutes >= 0)
                out << "  " << fast[i].code << " " << fast[i].name << " -> " << fast[i].exitCode
                    << " in " << fast[i].routeMinutes << " min\n";
        out << "\n--- Timeline ---\n";
        printTimeline(out);
        out << "\n--- Comparison with all runs this session ---\n";
        printHistory(out);
        return true;
    }
};

#endif
