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
#include <unordered_set>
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
    double faktor;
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
    // 1. Podrazumijevani faktor ako ulica nema tag "highway"
    double faktor = 1.8;

    // 2. Provjerimo da li ulica uopste ima "tags" i "highway" unutra
    if (el.isMember("tags") && el["tags"].isMember("highway")) {
        std::string tip = el["tags"]["highway"].asString();

        if(tip == "footway" || tip == "path" || tip == "steps" || tip == "cycleway" || tip == "pedestrian" || tip == "track" || tip == "service"){
            continue;
        }

        if (tip == "motorway" || tip == "motorway_link" || tip == "trunk" || tip == "trunk_link" || tip == "primary" || tip == "primary_link") {
            faktor = 1.0; // Tier 1: one najvece ulice, tipa Kobilja Glava, autocesta, il ako je neko edgy onda rajlovac
        } else if (tip == "secondary" || tip == "secondary_link") {
            faktor = 1.3; // Tier 2: ono malo ovece ulice al eto nisu glavne
        } else if (tip == "tertiary" || tip == "tertiary_link") {
            faktor = 1.7; // Tier 3: one nebitne ulice i tako to
        } else {
            faktor = 2.2; // Tier 4: residential, sokaci, mahale i tako ta nebitna mjesta
        }
    }

    const auto& nds = el["nodes"];
    for (Json::ArrayIndex i = 0; i + 1 < nds.size(); ++i) {
        long long u = nds[i].asInt64();
        long long v = nds[i + 1].asInt64();
        if (osmNodes().count(u) && osmNodes().count(v)) {
            double dist = haversineMeters(osmNodes()[u].lat, osmNodes()[u].lng,
            osmNodes()[v].lat, osmNodes()[v].lng);
            // Spremanje obadva smjera
            osmAdj()[u].push_back({v, dist, faktor});
            osmAdj()[v].push_back({u, dist, faktor});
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
            out["message"] = "OSM graf nije ucitan!";
            return out;
        }
        if (!input.isMember("points") || input["points"].size() < 2) {
            out["status"] = "error";
            out["message"] = "Potrebne su najmanje 2 tacke.";
            return out;
        }

        double tempC = -2.0;
        bool optimizeOrder = false;
        if (input.isMember("params")) {
            if (input["params"].isMember("tempC"))
                tempC = input["params"]["tempC"].asDouble();
            if (input["params"].isMember("optimizeOrder"))
                optimizeOrder = input["params"]["optimizeOrder"].asBool();
        }

        std::unordered_set<long long> blokiraniCvorovi;
        int brojblokiranihZona = 0;
        if(input.isMember("blocked") && input["blocked"].isArray()){
            for(const auto& b : input["blocked"]){
                if(!b.isMember("lat") || !b.isMember("lng")) continue;
                double bLat = b["lat"].asDouble();
                double bLang = b["lng"].asDouble();
                double radiusM = b.isMember("radiusM") ? b["radiusM"].asDouble(): 50.0;
                brojblokiranihZona++;

                for(const auto& [id, node] : osmNodes()){
                    if(osmAdj().find(id) == osmAdj().end()) continue;
                    if(haversineMeters(bLat, bLang, node.lat, node.lng) <= radiusM){
                        blokiraniCvorovi.insert(id);
                    }
                }
            }
        }

        // 1. Snapping svih kliknutih tacaka na najblize OSM raskrsnice
        struct Waypoint {
            int originalIdx;
            double clickLat;
            double clickLng;
            long long nodeId;
            int tier = 1;
        };

        std::vector<Waypoint> waypoints;
        for (Json::ArrayIndex i = 0; i < input["points"].size(); ++i) {
            double lat = input["points"][i]["lat"].asDouble();
            double lng = input["points"][i]["lng"].asDouble();
            int tier = 3;
            if(input["points"][i].isMember("tier")){
                tier = input["points"][i]["tier"].asInt();
            }
            long long nid = nadjiNajbliziCvor(lat, lng);
            if (nid != -1) {
                waypoints.push_back({static_cast<int>(i + 1), lat, lng, nid, tier});
            }
        }

        if (waypoints.size() < 2) {
            out["status"] = "error";
            out["message"] = "Nije moguce povezati odabrane tacke sa cestovnom mrezom.";
            return out;
        }

        // 2. Opciona TSP optimizacija redoslijeda (Nearest Neighbor od prve tacke)
        if (optimizeOrder && waypoints.size() > 2) {
            std::vector<Waypoint> ordered;
            std::vector<bool> visited(waypoints.size(), false);
            ordered.push_back(waypoints[0]);
            visited[0] = true;

            for (size_t step = 1; step < waypoints.size(); ++step) {
                int bestIdx = -1;
                int bestTier = 999; // searchamo sto manji broj tkd da je dobro da je sto veci broj
                double bestDist = std::numeric_limits<double>::max();
                const auto& lastNode = osmNodes()[ordered.back().nodeId];

                for (size_t j = 1; j < waypoints.size(); ++j) {
                    if (visited[j]) continue;
                    const auto& candNode = osmNodes()[waypoints[j].nodeId];
                    double d = haversineMeters(lastNode.lat, lastNode.lng, candNode.lat, candNode.lng);
                    if (waypoints[j].tier < bestTier || (waypoints[j].tier == bestTier && d < bestDist)) { //Ako ima veci prioritet i blizu je tacke
                        bestTier = waypoints[j].tier;
                        bestDist = d;
                        bestIdx = static_cast<int>(j);
                    }
                }
                if (bestIdx != -1) {
                    visited[bestIdx] = true;
                    ordered.push_back(waypoints[bestIdx]);
                }
            }
            waypoints = ordered;
        }

        // 3. Racunanje A* segmenata izmedju svake dvije uzastopne tacke
        std::vector<long long> fullPath;
        double totalMeters = 0.0;

        for (size_t i = 0; i + 1 < waypoints.size(); ++i) {
            double segMeters = 0.0;
            auto segPath = aStar(waypoints[i].nodeId, waypoints[i + 1].nodeId, tempC, blokiraniCvorovi, segMeters);
            if (segPath.empty()) {
                out["status"] = "error";
                out["message"] = "Prekid rute izmedju stanice " + std::to_string(i + 1) +
                                 " i " + std::to_string(i + 2) + ".";
                return out;
            }
            totalMeters += segMeters;
            if (i == 0) {
                fullPath.insert(fullPath.end(), segPath.begin(), segPath.end());
            } else {
                // Preskoci prvi cvor segmenta da se ne duplira spojna raskrsnica
                fullPath.insert(fullPath.end(), segPath.begin() + 1, segPath.end());
            }
        }

        out["status"] = "ok";
        out["message"] = optimizeOrder
            ? "Optimizovan redoslijed obilaska (" + std::to_string(waypoints.size()) + " tacaka)"
            : "Multi-stop ruta izracunata (" + std::to_string(waypoints.size()) + " tacaka)";

        // Metrike
        Json::Value metrics(Json::arrayValue);
        Json::Value m1;
        m1["label"] = "Ukupna udaljenost";
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.2f km", totalMeters / 1000.0);
        m1["value"] = std::string(buf);
        metrics.append(m1);

        Json::Value m2;
        m2["label"] = "Broj stanica";
        m2["value"] = std::to_string(waypoints.size());
        metrics.append(m2);

        Json::Value m3;
        m3["label"] = "Cvorova na ruti";
        m3["value"] = std::to_string(fullPath.size());
        metrics.append(m3);

        Json::Value m4;
        m4["label"] = "Prosj. rizik leda";
        m4["value"] = std::to_string(static_cast<int>(getrizikled(540.0, tempC) * 100)) + "%";
        metrics.append(m4);
        out["metrics"] = metrics;

        // Markeri sa rednim brojem posjete
        Json::Value markers(Json::arrayValue);
        for (size_t i = 0; i < waypoints.size(); ++i) {
            Json::Value mk;
            mk["tier"] = waypoints[i].tier;
            mk["lat"] = waypoints[i].clickLat;
            mk["lng"] = waypoints[i].clickLng;
            mk["step"] = static_cast<int>(i + 1);
            mk["title"] = (i == 0) ? "1. Start"
                        : (i + 1 == waypoints.size()) ? (std::to_string(i + 1) + ". Cilj")
                        : (std::to_string(i + 1) + ". Stanica");
            mk["info"] = "Kliknuta kao #" + std::to_string(waypoints[i].originalIdx);
            markers.append(mk);
        }
        out["markers"] = markers;

        // Koordinate kompletne rute
        Json::Value paths(Json::arrayValue);
        Json::Value routeObj;
        routeObj["color"] = optimizeOrder ? "#00ff9d" : "#00d2ff";
        routeObj["weight"] = 5;

        Json::Value coords(Json::arrayValue);
        for (long long id : fullPath) {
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

    static std::vector<long long> aStar(long long startId, long long goalId, double tempC, const std::unordered_set<long long>& blokiraniCvorovi, double& totalMeters) {
        if(blokiraniCvorovi.count(startId) || blokiraniCvorovi.count(goalId)){
            totalMeters = 0.0;
            return{};
        }
        if (startId == goalId) {
            totalMeters = 0.0;
            return {startId};
        }

        using PQItem = std::pair<double, long long>;
        std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;
        std::unordered_map<long long, double> gScore;
        std::unordered_map<long long, long long> cameFrom;

        gScore[startId] = 0.0;
        double ukUd = 0.0;
        pq.push(std::make_pair(haversineMeters(osmNodes()[startId].lat, osmNodes()[startId].lng,
                                               osmNodes()[goalId].lat, osmNodes()[goalId].lng), startId));

        while (!pq.empty()) {
            auto [f, current] = pq.top();
            pq.pop();

            if (current == goalId) {
                std::vector<long long> path;
                for(long long tren = goalId; tren != startId; tren = cameFrom[tren]){
                    path.push_back(tren);
                }
                path.push_back(startId);
                std::reverse(path.begin(), path.end());

                
                for(size_t i = 0; i + 1 < path.size(); ++i){
                    ukUd += haversineMeters(
                        osmNodes()[path[i]].lat, osmNodes()[path[i]].lng,
                        osmNodes()[path[i+1]].lat, osmNodes()[path[i+1]].lng
                    );
                }
                totalMeters = ukUd;
                return path;
            }

            for (const auto& edge : osmAdj()[current]) {
                if(blokiraniCvorovi.count(edge.to)) continue;
                double ef = edge.faktor;
                if(tempC <= 0.0 && edge.faktor > 1.0){
                    ef += 0.5;
                }
                double tentativeG = gScore[current] + (edge.weight * ef);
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