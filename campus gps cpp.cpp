#include "httplib.h"
#include "graph.h"

#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace std;

namespace {
    string readFileContent(const string& path) {
        ifstream file(path, ios::binary);
        if (!file.is_open()) return "";
        ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }

    bool isIntegerString(const string& s) {
        if (s.empty()) return false;
        size_t start = (s[0] == '-') ? 1 : 0;
        if (start == s.size()) return false;
        for (size_t i = start; i < s.size(); ++i) {
            if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
        }
        return true;
    }
} // namespace

int main() {
    CampusGraph campus;
    if (!campus.loadFromFile("map.txt")) {
        cerr << "Failed to load map.txt\n";
        return 1;
    }

    httplib::Server svr;
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        string html = readFileContent("index.html");
        if (html.empty()) {
            res.status = 404;
            res.set_content("index.html not found", "text/plain; charset=utf-8");
            return;
        }
        res.set_content(html, "text/html; charset=utf-8");
        });

    svr.Get("/campus-map.jpg", [](const httplib::Request&, httplib::Response& res) {
        string img = readFileContent("campus-map.jpg");
        if (img.empty()) {
            res.status = 404;
            res.set_content("campus-map.jpg not found", "text/plain; charset=utf-8");
            return;
        }
        res.set_content(img, "image/jpeg");
        });

    svr.Get("/api/nodes", [&campus](const httplib::Request&, httplib::Response& res) {
        res.set_content(campus.getNodesJson(), "application/json; charset=utf-8");
        });

    svr.Get("/api/route", [&campus](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("start") || !req.has_param("target")) {
            res.status = 400;
            res.set_content("{\"error\":\"Missing start or target\"}", "application/json; charset=utf-8");
            return;
        }

        string startStr = req.get_param_value("start");
        string targetStr = req.get_param_value("target");
        if (!isIntegerString(startStr) || !isIntegerString(targetStr)) {
            res.status = 400;
            res.set_content("{\"error\":\"Invalid start or target id\"}", "application/json; charset=utf-8");
            return;
        }

        int start = stoi(startStr);
        int target = stoi(targetStr);
        res.set_content(campus.getRouteJson(start, target), "application/json; charset=utf-8");
        });

    cout << "Campus GPS Server running at: http://localhost:8080\n";
    cout << "Open this link in your browser!\n";
    svr.listen("127.0.0.1", 8080);
    return 0;
}