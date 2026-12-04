
// Campus.h - campus graph and route-finding code.
// Rooms and exits are nodes; corridors are weighted edges.
#ifndef CAMPUS_H
#define CAMPUS_H

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cctype>
#include <cstdlib>
#include "DataStructures.h"

using namespace std;

const int INF = 1000000000;

inline string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
inline string toUpper(string s) {
    for (size_t i = 0; i < s.size(); i++) s[i] = (char)toupper((unsigned char)s[i]);
    return s;
}
inline bool isNumber(const string& s) {
    if (s.empty() || s.size() > 6) return false;
    for (size_t i = 0; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
    return true;
}
inline string intToStr(int v) {
    ostringstream o;
    o << v;
    return o.str();
}
inline void splitCsv(const string& line, DynArray<string>& parts) {
    string cell;
    istringstream ss(line);
    while (getline(ss, cell, ',')) parts.push(trim(cell));
}

// graph types
enum NodeType { NODE_ROOM, NODE_HALL, NODE_STAIR, NODE_EXIT };

inline const char* typeName(NodeType t) {
    switch (t) {
        case NODE_ROOM:  return "ROOM";
        case NODE_HALL:  return "HALL";
        case NODE_STAIR: return "STAIR";
        default:         return "EXIT";
    }
}

struct Edge {
    int to;
    int minutes;
    bool blocked;                        // barricaded / impassable corridor
    Edge() : to(-1), minutes(0), blocked(false) {}
    Edge(int t, int m) : to(t), minutes(m), blocked(false) {}
};

struct Node {
    string code;                    // short unique id, e.g. R204
    string name;
    NodeType type;
    int value;                           // ROOM: people inside, EXIT: people/minute
    Node() : type(NODE_HALL), value(0) {}
};

struct HeapItem {
    int node;
    int dist;
    HeapItem() : node(-1), dist(0) {}
    HeapItem(int n, int d) : node(n), dist(d) {}
};
inline bool closerFirst(const HeapItem& a, const HeapItem& b) { return a.dist < b.dist; }

//  Campus 
class Campus {
private:
    DynArray<Node> nodes;
    DynArray< LinkedList<Edge> > adj;
    HashTable nodeIndex;                 // code-> index   (O(1) room lookup)
    HashTable threats;                   // code-> minute it was overrun

public:
    // file loading 
    bool loadFromFiles(const string& mapFile, const string& connFile, string& err) {
        nodes.clear(); adj.clear(); nodeIndex.clear(); threats.clear();

        ifstream in(mapFile.c_str());
        if (!in) { err = "Cannot open " + mapFile; return false; }
        string line;
        int lineNo = 0;
        int exitCount = 0;
        while (getline(in, line)) {
            lineNo++;
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            DynArray<string> p;
            splitCsv(line, p);
            if (p.size() != 4) { err = mapFile + " line " + intToStr(lineNo) + ": expected code,name,type,value"; return false; }
            Node nd;
            nd.code = toUpper(p[0]);
            nd.name = p[1];
            string t = toUpper(p[2]);
            if (t == "ROOM") nd.type = NODE_ROOM;
            else if (t == "HALL") nd.type = NODE_HALL;
            else if (t == "STAIR") nd.type = NODE_STAIR;
            else if (t == "EXIT") nd.type = NODE_EXIT;
            else { err = mapFile + " line " + intToStr(lineNo) + ": unknown type '" + p[2] + "'"; return false; }
            if (!isNumber(p[3])) { err = mapFile + " line " + intToStr(lineNo) + ": value must be a whole number"; return false; }
            nd.value = atoi(p[3].c_str());
            if (nd.type == NODE_EXIT) {
                if (nd.value < 1) { err = mapFile + " line " + intToStr(lineNo) + ": exit throughput must be at least 1"; return false; }
                exitCount++;
            }
            if (nodeIndex.contains(nd.code)) { err = mapFile + " line " + intToStr(lineNo) + ": duplicate code " + nd.code; return false; }
            nodeIndex.insert(nd.code, nodes.size());
            nodes.push(nd);
            adj.push(LinkedList<Edge>());
        }
        in.close();
        if (nodes.size() == 0) { err = mapFile + " contains no locations"; return false; }
        if (exitCount == 0) { err = mapFile + " has no EXIT locations"; return false; }

        ifstream cin2(connFile.c_str());
        if (!cin2) { err = "Cannot open " + connFile; return false; }
        lineNo = 0;
        while (getline(cin2, line)) {
            lineNo++;
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            DynArray<string> p;
            splitCsv(line, p);
            if (p.size() != 3) { err = connFile + " line " + intToStr(lineNo) + ": expected from,to,minutes"; return false; }
            int a = indexOf(toUpper(p[0]));
            int b = indexOf(toUpper(p[1]));
            if (a < 0 || b < 0) { err = connFile + " line " + intToStr(lineNo) + ": unknown location code"; return false; }
            if (a == b) { err = connFile + " line " + intToStr(lineNo) + ": a corridor cannot loop to itself"; return false; }
            if (!isNumber(p[2]) || atoi(p[2].c_str()) < 1) { err = connFile + " line " + intToStr(lineNo) + ": minutes must be 1 or more"; return false; }
            int m = atoi(p[2].c_str());
            adj[a].pushBack(Edge(b, m));
            adj[b].pushBack(Edge(a, m));
        }
        return true;
    }

    // queries 
    int nodeCount() const { return nodes.size(); }
    const Node& node(int i) const { return nodes[i]; }
    int indexOf(const string& code) const {
        int v;
        return nodeIndex.find(code, v) ? v : -1;
    }
    bool isOverrun(int i) const { return threats.contains(nodes[i].code); }
    int overrunMinute(int i) const {
        int v;
        return threats.find(nodes[i].code, v) ? v : -1;
    }
    void overrun(int i, int minute) { threats.insert(nodes[i].code, minute); }
    void clearOutbreak() { threats.clear(); }

    int edgeMinutes(int a, int b) const {
        for (LinkedList<Edge>::Iterator it = adj[a].begin(); it.valid(); it.next())
            if (it.value().to == b) return it.value().minutes;
        return INF;
    }
    bool edgeBlocked(int a, int b) const {          // true if blocked OR missing
        for (LinkedList<Edge>::Iterator it = adj[a].begin(); it.valid(); it.next())
            if (it.value().to == b) return it.value().blocked;
        return true;
    }
    bool blockCorridor(int a, int b) {
        bool found = false;
        for (LinkedList<Edge>::Iterator it = adj[a].begin(); it.valid(); it.next())
            if (it.value().to == b) { it.value().blocked = true; found = true; }
        for (LinkedList<Edge>::Iterator it = adj[b].begin(); it.valid(); it.next())
            if (it.value().to == a) it.value().blocked = true;
        return found;
    }

    //  BFS 
    // Can this location still reach ANY open exit?
    bool canReachExit(int src) const {
        int n = nodes.size();
        if (isOverrun(src)) return false;
        bool* seen = new bool[n];
        for (int i = 0; i < n; i++) seen[i] = false;
        Queue<int> q;
        q.enqueue(src);
        seen[src] = true;
        bool found = false;
        int cur;
        while (!found && q.dequeue(cur)) {
            if (nodes[cur].type == NODE_EXIT) { found = true; break; }
            for (LinkedList<Edge>::Iterator it = adj[cur].begin(); it.valid(); it.next()) {
                const Edge& e = it.value();
                if (e.blocked || seen[e.to] || isOverrun(e.to)) continue;
                seen[e.to] = true;
                q.enqueue(e.to);
            }
        }
        delete[] seen;
        return found;
    }

    // Multi-source BFS: number of corridor hops from the nearest overrun place.
    // Barricaded corridors stop the outbreak, so they are skipped here too.
    void threatHops(int* hops) const {
        int n = nodes.size();
        Queue<int> q;
        for (int i = 0; i < n; i++) {
            if (isOverrun(i)) { hops[i] = 0; q.enqueue(i); }
            else hops[i] = INF;
        }
        int cur;
        while (q.dequeue(cur)) {
            for (LinkedList<Edge>::Iterator it = adj[cur].begin(); it.valid(); it.next()) {
                const Edge& e = it.value();
                if (e.blocked || hops[e.to] != INF) continue;
                hops[e.to] = hops[cur] + 1;
                q.enqueue(e.to);
            }
        }
    }

    // Dijkstra 
    // Overrun places and barricaded corridors are treated as removed.
    void dijkstra(int src, int* dist, int* prev) const {
        int n = nodes.size();
        for (int i = 0; i < n; i++) { dist[i] = INF; prev[i] = -1; }
        if (src < 0 || src >= n || isOverrun(src)) return;
        PriorityQueue<HeapItem> pq(closerFirst);
        dist[src] = 0;
        pq.push(HeapItem(src, 0));
        HeapItem cur;
        while (pq.pop(cur)) {
            if (cur.dist > dist[cur.node]) continue;            // stale entry
            for (LinkedList<Edge>::Iterator it = adj[cur.node].begin(); it.valid(); it.next()) {
                const Edge& e = it.value();
                if (e.blocked || isOverrun(e.to)) continue;
                int nd = cur.dist + e.minutes;
                if (nd < dist[e.to]) {
                    dist[e.to] = nd;
                    prev[e.to] = cur.node;
                    pq.push(HeapItem(e.to, nd));
                }
            }
        }
    }

    // Reconstruct src..dst as a linked list (built back-to-front with pushFront)
    LinkedList<int> buildPath(const int* prev, int src, int dst) const {
        LinkedList<int> path;
        int cur = dst;
        while (cur != -1) {
            path.pushFront(cur);
            if (cur == src) break;
            cur = prev[cur];
        }
        return path;
    }

    // outbreak 
    // One spreading step: every overrun place infects its open neighbours.
    // `newly` receives the infected indices, `from` the place each came from.
    void spreadOnce(int minute, DynArray<int>& newly, DynArray<int>& from) {
        int n = nodes.size();
        newly.clear(); from.clear();
        bool* mark = new bool[n];
        for (int i = 0; i < n; i++) mark[i] = false;
        for (int i = 0; i < n; i++) {
            if (!isOverrun(i)) continue;
            for (LinkedList<Edge>::Iterator it = adj[i].begin(); it.valid(); it.next()) {
                const Edge& e = it.value();
                if (e.blocked || isOverrun(e.to) || mark[e.to]) continue;
                mark[e.to] = true;
                newly.push(e.to);
                from.push(i);
            }
        }
        for (int k = 0; k < newly.size(); k++) overrun(newly[k], minute);
        delete[] mark;
    }

    //  display 
    void print(ostream& os) const {
        os << "\n=== CAMPUS MAP (" << nodes.size() << " locations) ===\n";
        for (int i = 0; i < nodes.size(); i++) {
            const Node& nd = nodes[i];
            os << nd.code << "  " << nd.name << "  [" << typeName(nd.type);
            if (nd.type == NODE_ROOM) os << ", " << nd.value << " people";
            if (nd.type == NODE_EXIT) os << ", " << nd.value << " people/min";
            os << "]";
            if (isOverrun(i)) os << "  ** OVERRUN since minute " << overrunMinute(i) << " **";
            os << "\n";
            for (LinkedList<Edge>::Iterator it = adj[i].begin(); it.valid(); it.next()) {
                const Edge& e = it.value();
                os << "      -> " << nodes[e.to].code << " (" << e.minutes << " min)";
                if (e.blocked) os << " [BARRICADED]";
                if (isOverrun(e.to)) os << " [overrun]";
                os << "\n";
            }
        }
        os << "(hash table: " << nodeIndex.bucketCount() << " buckets, "
           << nodeIndex.rehashCount() << " rehashes)\n";
    }
};

#endif
