#pragma once
#include <json/json.h>
#include <algorithm>
#include <vector>
#include <string>
#include <cmath>
#include <fstream>
#include <queue>
#include <limits>
#include <unordered_map>
#include <iostream>

struct Cvor {
    int id;
    std::string ime;
    double geoduzina;
    double geosirina;
    double nadmorskaV;
    double smogInd;
};

struct OsmNode {
    long long id;
    double lat;
    double lng;
};

struct OsmEdge {
    long long to;
    double weight;
};

class SarajevoSolver {
public:
    static std::vector<Cvor> getCvorovi() {
        return {
            {1, "Vijecnica", 43.8591, 18.4335, 545.0, 165.0},
            {2, "Marijin Dvor", 43.8553, 18.4083, 535.0, 190.0},
            {3, "Otoka", 43.8486, 18.3664, 515.0, 215.0},
            {4, "Vratnik (Uspon)", 43.8635, 18.4368, 630.0, 110.0},
            {5, "Skenderija", 43.8548, 18.4142, 538.0, 180.0}
        };
    }

    static double getrizikled(double nadmorskaV, double tempC) {
        if (tempC > 2.0) return 0.1;
        double nVFak = (nadmorskaV - 500.0) / 200.0;
        double rizik = 0.5 + nVFak - (tempC * 0.1);
        return std::max(0.0, std::min(1.0, rizik));
    }

    static bool ucitajOsmGraf(const std::string& osmJsonPath) {
        std::ifstream file(osmJsonPath);
        if (!file.is_open()) {
            std::cerr << "[ERROR] Ne mogu otvoriti: " << osmJsonPath << std::endl;
            return false;
        }

        Json::Value root;
        Json::CharReaderBuilder builder;
        std::string errs;
        if (!Json::parseFromStream(builder, file, &root, &errs)) {
            std::cerr << "[ERROR] JSON parse greska: " << errs << std::endl;
            return false;
        }

        osmNodes().clear();
        osmAdj().clear();

        const auto& elements = root["elements"];
        for (const auto& el : elements) {
            if (el["type"].asString() == "node") {
                long long id = el["id"].asInt64();
                osmNodes()[id] = {id, el["lat"].asDouble(), el["lon"].asDouble()};
            }
        }

        for (const auto& el : elements) {
            if (el["type"].asString() == "way" && el.isMember("nodes")) {
                const auto& nds = el["nodes"];
                for (Json::ArrayIndex i = 0; i + 1 < nds.size(); ++i) {
                    long long u = nds[i].asInt64();
                    long long v = nds[i + 1].asInt64();
                    if (osmNodes().count(u) && osmNodes().count(v)) {
                        double dist = haversineMeters(osmNodes()[u].lat, osmNodes()[u].lng,
                                                      osmNodes()[v].lat, osmNodes()[v].lng);
                        osmAdj()[u].push_back({v, dist});
                        osmAdj()[v].push_back({u, dist});
                    }
                }
            }
        }

        std::cout << "[OK] Ucitano " << osmNodes().size() << " OSM cvorova i "
                  << osmAdj().size() << " raskrsnica." << std::endl;
        return !osmNodes().empty();
    }

    static Json::Value rijesiRutu(const Json::Value& input) {
        Json::Value out;
        if (osmNodes().empty()) {
            out["status"] = "error";
            out["message"] = "OSM graf nije ucitan! Pozovi SarajevoSolver::ucitajOsmGraf u main.cpp.";
            return out;
        }
        if (!input.isMember("points") || input["points"].size() < 2) {
            out["status"] = "error";
            out["message"] = "Potrebne su najmanje 2 tacke (start i cilj).";
            return out;
        }

        double sLat = input["points"][0]["lat"].asDouble();
        double sLng = input["points"][0]["lng"].asDouble();
        double eLat = input["points"][1]["lat"].asDouble();
        double eLng = input["points"][1]["lng"].asDouble();

        double tempC = 0.0;
        if (input.isMember("params") && input["params"].isMember("tempC")) {
            tempC = input["params"]["tempC"].asDouble();
        }

        long long startNode = nadjiNajbliziCvor(sLat, sLng);
        long long endNode = nadjiNajbliziCvor(eLat, eLng);

        double totalMeters = 0.0;
        auto nodePath = aStar(startNode, endNode, totalMeters);

        if (nodePath.empty()) {
            out["status"] = "error";
            out["message"] = "Ruta izmedju odabranih tacaka nije pronadjena.";
            return out;
        }

        out["status"] = "ok";
        out["message"] = "Ruta uspjesno izracunata";

        Json::Value metrics(Json::arrayValue);
        Json::Value m1;
        m1["label"] = "Udaljenost";
        m1["value"] = std::to_string(std::round(totalMeters / 10.0) / 100.0).substr(0, 4) + " km";
        metrics.append(m1);

        Json::Value m2;
        m2["label"] = "Cvorova na ruti";
        m2["value"] = std::to_string(nodePath.size());
        metrics.append(m2);

        Json::Value m3;
        m3["label"] = "Prosj. rizik leda";
        m3["value"] = std::to_string(static_cast<int>(getrizikled(540.0, tempC) * 100)) + "%";
        metrics.append(m3);
        out["metrics"] = metrics;

        Json::Value paths(Json::arrayValue);
        Json::Value routeObj;
        routeObj["color"] = "#00d2ff";
        routeObj["weight"] = 5;

        Json::Value coords(Json::arrayValue);
        for (long long id : nodePath) {
            Json::Value pt(Json::arrayValue);
            pt.append(osmNodes()[id].lat);
            pt.append(osmNodes()[id].lng);
            coords.append(pt);
        }
        routeObj["coords"] = coords;
        paths.append(routeObj);
        out["paths"] = paths;

        return out;
    }

private:
    static std::unordered_map<long long, OsmNode>& osmNodes() {
        static std::unordered_map<long long, OsmNode> instance;
        return instance;
    }

    static std::unordered_map<long long, std::vector<OsmEdge>>& osmAdj() {
        static std::unordered_map<long long, std::vector<OsmEdge>> instance;
        return instance;
    }

    static double haversineMeters(double lat1, double lng1, double lat2, double lng2) {
        constexpr double R = 6371000.0;
        constexpr double PI = 3.14159265358979323846;
        double dLat = (lat2 - lat1) * PI / 180.0;
        double dLng = (lng2 - lng1) * PI / 180.0;
        double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
                   std::cos(lat1 * PI / 180.0) * std::cos(lat2 * PI / 180.0) *
                   std::sin(dLng / 2) * std::sin(dLng / 2);
        return R * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
    }

    static long long nadjiNajbliziCvor(double lat, double lng) {
        long long bestId = -1;
        double bestDist = std::numeric_limits<double>::max();
        for (const auto& [id, node] : osmNodes()) {
            if (osmAdj().find(id) == osmAdj().end()) continue;
            double d = haversineMeters(lat, lng, node.lat, node.lng);
            if (d < bestDist) {
                bestDist = d;
                bestId = id;
            }
        }
        return bestId;
    }

    static std::vector<long long> aStar(long long startId, long long goalId, double& totalMeters) {
        using PQItem = std::pair<double, long long>;
        std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;
        std::unordered_map<long long, double> gScore;
        std::unordered_map<long long, long long> cameFrom;

        gScore[startId] = 0.0;
        pq.push(std::make_pair(haversineMeters(osmNodes()[startId].lat, osmNodes()[startId].lng,
                                               osmNodes()[goalId].lat, osmNodes()[goalId].lng), startId));

        while (!pq.empty()) {
            auto [f, current] = pq.top();
            pq.pop();

            if (current == goalId) {
                totalMeters = gScore[goalId];
                std::vector<long long> path;
                for (long long curr = goalId; curr != startId; curr = cameFrom[curr]) {
                    path.push_back(curr);
                }
                path.push_back(startId);
                std::reverse(path.begin(), path.end());
                return path;
            }

            for (const auto& edge : osmAdj()[current]) {
                double tentativeG = gScore[current] + edge.weight;
                if (!gScore.count(edge.to) || tentativeG < gScore[edge.to]) {
                    cameFrom[edge.to] = current;
                    gScore[edge.to] = tentativeG;
                    double h = haversineMeters(osmNodes()[edge.to].lat, osmNodes()[edge.to].lng,
                                               osmNodes()[goalId].lat, osmNodes()[goalId].lng);
                    pq.push(std::make_pair(tentativeG + h, edge.to));
                }
            }
        }
        totalMeters = 0.0;
        return {};
    }
};