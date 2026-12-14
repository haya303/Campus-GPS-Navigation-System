#pragma once

#include <string>
#include <vector>
using namespace std;
struct Edge {
    int to;
    double dist_ft;
    std::string direction;
};

struct NodeInfo {
    string name;
    double x = 50.0;
    double y = 50.0;
};

struct NodeState {
    int node;
    double dist;
    bool operator>(const NodeState& other) const {
        return dist > other.dist;
    }
};

class CampusGraph {
public:
    bool loadFromFile(const string& filename);
    string getNodesJson() const;
    string getRouteJson(int start, int target) const;

private:
    string unit_ = "FT";
    vector<NodeInfo> nodes_;
    vector<vector<Edge>> adj_;
};
