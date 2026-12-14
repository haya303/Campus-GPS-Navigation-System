#include "graph.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>

using namespace std;

namespace {
    string normalizeText(const string& text) {
        string result;
        for (unsigned char ch : text) {
            if (ch == '_') {
                result.push_back(' ');
            }
            else {
                result.push_back(static_cast<char>(tolower(ch)));
            }
        }
        while (!result.empty() && result.front() == ' ') result.erase(result.begin());
        while (!result.empty() && result.back() == ' ') result.pop_back();
        return result;
    }

    string formatPlaceName(const string& rawName) {
        string formatted = rawName;
        replace(formatted.begin(), formatted.end(), '_', ' ');
        return formatted;
    }

    string escapeJson(const string& s) {
        string out;
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += "\\n";
            else out += c;
        }
        return out;
    }

    string buildDetailedAction(const string& rawDir) {
        string key = normalizeText(rawDir);
        if (key == "straight" || key == "continue straight" || key == "go straight") {
            return "continue straight";
        }
        if (key == "right" || key == "turn right") {
            return "turn right";
        }
        if (key == "left" || key == "turn left") {
            return "turn left";
        }
        if (key == "slight right" || key == "slight_right") {
            return "bear slightly right";
        }
        if (key == "slight left" || key == "slight_left") {
            return "bear slightly left";
        }
        if (key == "u turn" || key == "uturn" || key == "u_turn") {
            return "make a U-turn";
        }

        string custom = rawDir;
        replace(custom.begin(), custom.end(), '_', ' ');
        return custom;
    }
} // namespace

bool CampusGraph::loadFromFile(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "Error: Could not open " << filename << "\n";
        return false;
    }

    nodes_.clear();
    adj_.clear();

    string line;
    while (getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;

        istringstream iss(line);
        string tag;
        iss >> tag;

        if (tag == "UNIT") {
            iss >> unit_;
        }
        else if (tag == "NODES") {
            int n = 0;
            iss >> n;
            nodes_.assign(n, {});
            adj_.assign(n, {});

            //string rest;
            //getline(file, rest);

            int loadedNodes = 0;
            string nodeLine;
            while (loadedNodes < n && getline(file, nodeLine)) {
                if (nodeLine.empty() || nodeLine[0] == '#') continue;
                istringstream niss(nodeLine);
                int id;
                string name;
                double x = 50.0, y = 50.0;
                if (niss >> id >> name) {
                    niss >> x >> y;
                    if (id >= 0 && id < n) {
                        nodes_[id] = { name, x, y };
                        ++loadedNodes;
                    }
                }
            }
        }
        else if (tag == "EDGES") {
            int m = 0;
            iss >> m;

            //string rest;
           // getline(file, rest);

            int loaded = 0;
            string edgeLine;
            while (loaded < m && getline(file, edgeLine)) {
                if (edgeLine.empty() || edgeLine[0] == '#') continue;
                istringstream eiss(edgeLine);
                int u, v;
                double d_ft;
                string dir = "straight";
                if (eiss >> u >> v >> d_ft) {
                    string optionalDir;
                    if (eiss >> optionalDir && !optionalDir.empty()) {
                        dir = optionalDir;
                    }
                    if (u >= 0 && u < static_cast<int>(adj_.size()) &&
                        v >= 0 && v < static_cast<int>(adj_.size())) {
                        adj_[u].push_back({ v, d_ft, dir });
                        adj_[v].push_back({ u, d_ft, dir });
                        ++loaded;
                    }
                }
            }
        }
    }

    return !nodes_.empty();
}

string CampusGraph::getNodesJson() const {
    ostringstream out;
    out << fixed << setprecision(2);
    out << "{\"unit\":\"" << escapeJson(unit_) << "\",\"nodes\":[";
    for (size_t i = 0; i < nodes_.size(); ++i) {
        out << "{\"id\":" << i
            << ",\"name\":\"" << escapeJson(formatPlaceName(nodes_[i].name)) << "\""
            << ",\"x\":" << nodes_[i].x
            << ",\"y\":" << nodes_[i].y << "}";
        if (i + 1 < nodes_.size()) out << ",";
    }
    out << "]}";
    return out.str();
}

string CampusGraph::getRouteJson(int start, int target) const {
    int n = static_cast<int>(adj_.size());
    if (start < 0 || start >= n || target < 0 || target >= n) {
        return "{\"error\":\"Invalid start or target location.\"}";
    }

    if (start == target) {
        ostringstream out;
        out << "{\"unit\":\"" << escapeJson(unit_) << "\","
            << "\"totalDistance\":0,"
            << "\"path\":[{\"id\":" << start
            << ",\"name\":\"" << escapeJson(formatPlaceName(nodes_[start].name)) << "\""
            << ",\"x\":" << nodes_[start].x << ",\"y\":" << nodes_[start].y << "}],"
            << "\"directions\":[\"You are already at " << escapeJson(formatPlaceName(nodes_[start].name)) << ".\"]}";
        return out.str();
    }

    const double INF = numeric_limits<double>::infinity();
    vector<double> dist(n, INF);
    vector<int> parent(n, -1);
    vector<string> parentDir(n, "straight");

    priority_queue<NodeState, vector<NodeState>, greater<NodeState>> pq;
    dist[start] = 0.0;
    pq.push({ start, 0.0 });

    while (!pq.empty()) {
        NodeState cur = pq.top();
        pq.pop();

        int u = cur.node;
        if (cur.dist > dist[u]) continue;
        if (u == target) break;

        for (const auto& edge : adj_[u]) {
            int v = edge.to;
            double nextDist = dist[u] + edge.dist_ft;
            if (nextDist < dist[v]) {
                dist[v] = nextDist;
                parent[v] = u;
                parentDir[v] = edge.direction;
                pq.push({ v, nextDist });
            }
        }
    }

    if (dist[target] == INF) {
        return "{\"error\":\"No path found between the selected locations.\"}";
    }

    vector<int> path;
    for (int cur = target; cur != -1; cur = parent[cur]) {
        path.push_back(cur);
    }
    reverse(path.begin(), path.end());

    ostringstream out;
    out << fixed << setprecision(2);
    out << "{\"unit\":\"" << escapeJson(unit_) << "\","
        << "\"totalDistance\":" << dist[target] << ","
        << "\"path\":[";

    for (size_t i = 0; i < path.size(); ++i) {
        int id = path[i];
        out << "{\"id\":" << id
            << ",\"name\":\"" << escapeJson(formatPlaceName(nodes_[id].name)) << "\""
            << ",\"x\":" << nodes_[id].x
            << ",\"y\":" << nodes_[id].y << "}";
        if (i + 1 < path.size()) out << ",";
    }

    out << "],\"directions\":[";
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        int fromNode = path[i];
        int toNode = path[i + 1];
        double stepDist = dist[toNode] - dist[fromNode];
        string action = buildDetailedAction(parentDir[toNode]);

        ostringstream stepText;
        stepText << fixed << setprecision(2);
        if (i == 0) {
            action[0] = static_cast<char>(toupper(static_cast<unsigned char>(action[0])));
            stepText << "Start: " << action << " from " << formatPlaceName(nodes_[fromNode].name)
                << " toward " << formatPlaceName(nodes_[toNode].name)
                << " (" << stepDist << " " << unit_ << ")";
        }
        else {
            action[0] = static_cast<char>(tolower(static_cast<unsigned char>(action[0])));
            stepText << "Then " << action << " to " << formatPlaceName(nodes_[toNode].name)
                << " (" << stepDist << " " << unit_ << ")";
        }

        out << "\"" << escapeJson(stepText.str()) << "\"";
        if (i + 1 < path.size() - 1) out << ",";
    }
    out << "]}";
    return out.str();
} 