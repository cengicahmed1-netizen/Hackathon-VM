#pragma once
#include <json/json.h>
#include <algorithm>
#include <vector>
#include <string>
#include <cmath>
#include <random>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <queue>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <iostream>

// Mjerna tačka (senzorska lokacija) u Sarajevu
struct Cvor {
    int id;
    std::string ime;
    double geoduzina;
    double geosirina;
    double nadmorskaV;
    double smogInd;
};

// Čvor (raskrsnica ili tačka) iz OpenStreetMap grafa
struct OsmNode {
    long long id;
    double lat;
    double lng;
};

// Usmerena grana u grafu: ciljni čvor, udaljenost (m) i težinski faktor ulice
struct OsmEdge {
    long long to;
    double weight;
    double faktor;
};

// Glavni routing engine: učitavanje OSM grafa, podjela flote i A* algoritam
class SarajevoSolver {
public:
    // Vraća fiksne mjerne tačke za prikaz smoga i rizika poledice na mapi
    static std::vector<Cvor> getCvorovi() {
        return {
            {1, "Vijecnica", 43.8591, 18.4335, 545.0, 165.0},
            {2, "Marijin Dvor", 43.8553, 18.4083, 535.0, 190.0},
            {3, "Otoka", 43.8486, 18.3664, 515.0, 215.0},
            {4, "Vratnik (Uspon)", 43.8635, 18.4368, 630.0, 110.0},
            {5, "Skenderija", 43.8548, 18.4142, 538.0, 180.0}
        };
    }

    // Procjena rizika poledice [0.0 - 1.0] na osnovu nadmorske visine i temperature
    static double getrizikled(double nadmorskaV, double tempC) {
        if (tempC > 2.0) return 0.1;
        double nVFak = (nadmorskaV - 500.0) / 200.0;
        double rizik = 0.5 + nVFak - (tempC * 0.1);
        return std::max(0.0, std::min(1.0, rizik));
    }

    // Učitava OpenStreetMap JSON u memoriju i gradi listu susjedstva za A*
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

        // 1. prolaz: spremanje svih OSM čvorova (id -> lat, lon)
        const auto& elements = root["elements"];
        for (const auto& el : elements) {
            if (el["type"].asString() == "node") {
                long long id = el["id"].asInt64();
                osmNodes()[id] = {id, el["lat"].asDouble(), el["lon"].asDouble()};
            }
        }

        // 2. prolaz: izgradnja grana (ulica) i dodjela težinskih faktora po tipu ceste
        for (const auto& el : elements) {
            if (el["type"].asString() == "way" && el.isMember("nodes")) {
                // Podrazumijevani faktor ako ulica nema tag "highway"
                double faktor = 1.8;

                // Filtriranje pješačkih/servisnih staza i ponderisanje prema prioritetu ceste
                if (el.isMember("tags") && el["tags"].isMember("highway")) {
                    std::string tip = el["tags"]["highway"].asString();

                    if (tip == "footway" || tip == "path" || tip == "steps" || tip == "cycleway" || tip == "pedestrian" || tip == "track" || tip == "service") {
                        continue;
                    }

                    if (tip == "motorway" || tip == "motorway_link" || tip == "trunk" || tip == "trunk_link" || tip == "primary" || tip == "primary_link") {
                        faktor = 1.0; // Tier 1: glavne saobraćajnice i magistrale
                    } else if (tip == "secondary" || tip == "secondary_link") {
                        faktor = 1.3; // Tier 2: veće gradske ceste
                    } else if (tip == "tertiary" || tip == "tertiary_link") {
                        faktor = 1.7; // Tier 3: lokalne povezujuće ulice
                    } else {
                        faktor = 2.2; // Tier 4: sporedne / stambene ulice
                    }
                }

                const auto& nds = el["nodes"];
                for (Json::ArrayIndex i = 0; i + 1 < nds.size(); ++i) {
                    long long u = nds[i].asInt64();
                    long long v = nds[i + 1].asInt64();
                    if (osmNodes().count(u) && osmNodes().count(v)) {
                        double dist = haversineMeters(osmNodes()[u].lat, osmNodes()[u].lng,
                                                      osmNodes()[v].lat, osmNodes()[v].lng);
                        // Dodajemo oba smjera (dvosmjerni graf)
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

    // Glavna metoda za /api/solve: obrađuje blokade, raspoređuje flotu i vraća rute + metrike
    static Json::Value rijesiRutu(const Json::Value& input) {
        Json::Value out;
        if (osmNodes().empty()) {
            out["status"] = "error";
            out["message"] = "OSM graf nije ucitan!";
            return out;
        }
        if (input.isMember("params") && input["params"].isMember("mode") &&
    input["params"]["mode"].asString() == "fullCity") {
    return rijesiCijeliGrad(input);
}
        if (!input.isMember("points") || input["points"].size() < 2) {
            out["status"] = "error";
            out["message"] = "Potrebne su najmanje 2 tacke.";
            return out;
        }

        // Čitanje parametara iz frontend zahtjeva (ograničenje flote: 1 do 35 vozila)
        double tempC = -2.0;
bool optimizeOrder = false;
int brVozila = 1;
std::string fleetType = "auto";

if (input.isMember("params")) {
    if (input["params"].isMember("tempC"))
        tempC = input["params"]["tempC"].asDouble();
    if (input["params"].isMember("optimizeOrder"))
        optimizeOrder = input["params"]["optimizeOrder"].asBool();
    if (input["params"].isMember("vehicleCount"))
        brVozila = std::max(1, std::min(35, input["params"]["vehicleCount"].asInt()));
    if (input["params"].isMember("fleetType"))
        fleetType = input["params"]["fleetType"].asString();
}


        // Označavanje svih OSM čvorova koji padaju unutar aktivnih blokiranih zona
        std::unordered_set<long long> blokiraniCvorovi;
        int brojblokiranihZona = 0;
        if (input.isMember("blocked") && input["blocked"].isArray()) {
            for (const auto& b : input["blocked"]) {
                if (!b.isMember("lat") || !b.isMember("lng")) continue;
                double bLat = b["lat"].asDouble();
                double bLang = b["lng"].asDouble();
                double radiusM = b.isMember("radiusM") ? b["radiusM"].asDouble() : 50.0;
                brojblokiranihZona++;

                for (const auto& [id, node] : osmNodes()) {
                    if (osmAdj().find(id) == osmAdj().end()) continue;
                    if (haversineMeters(bLat, bLang, node.lat, node.lng) <= radiusM) {
                        blokiraniCvorovi.insert(id);
                    }
                }
            }
        }

        // 1. Snapping kliknutih tačaka sa mape na najbliže čvorove cestovne mreže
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
            if (input["points"][i].isMember("tier")) {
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

        // 2. Podjela stanica po floti (waypoints[0] je baza / zajednički start za sva vozila)
        int activeVehicleLimit = std::min(brVozila, static_cast<int>(waypoints.size()) - 1);
        std::vector<std::vector<Waypoint>> fleetRoutes(activeVehicleLimit);
        for (int v = 0; v < activeVehicleLimit; ++v) {
            fleetRoutes[v].push_back(waypoints[0]);
        }

        // Sve tačke osim baze su ciljevi za čišćenje
        std::vector<Waypoint> targets(waypoints.begin() + 1, waypoints.end());

        if (optimizeOrder && targets.size() > 1) {
            // Sortiranje po prioritetu (Tier 1 bolnice -> Tier 2 škole -> Tier 3 ostalo)
            std::stable_sort(targets.begin(), targets.end(), [](const Waypoint& a, const Waypoint& b) {
                return a.tier < b.tier;
            });
        }

        if (activeVehicleLimit == 1) {
            // Jedno vozilo: Nearest Neighbor optimizacija redoslijeda unutar istog Tier-a
            if (optimizeOrder && targets.size() > 1) {
                std::vector<bool> used(targets.size(), false);
                for (size_t step = 0; step < targets.size(); ++step) {
                    int bestIdx = -1;
                    int bestTier = 999;
                    double bestDist = std::numeric_limits<double>::max();
                    const auto& lastNode = osmNodes()[fleetRoutes[0].back().nodeId];

                    for (size_t j = 0; j < targets.size(); ++j) {
                        if (used[j]) continue;
                        const auto& candNode = osmNodes()[targets[j].nodeId];
                        double d = haversineMeters(lastNode.lat, lastNode.lng, candNode.lat, candNode.lng);
                        if (targets[j].tier < bestTier || (targets[j].tier == bestTier && d < bestDist)) {
                            bestTier = targets[j].tier;
                            bestDist = d;
                            bestIdx = static_cast<int>(j);
                        }
                    }
                    if (bestIdx != -1) {
                        used[bestIdx] = true;
                        fleetRoutes[0].push_back(targets[bestIdx]);
                    }
                }
            } else {
                fleetRoutes[0].insert(fleetRoutes[0].end(), targets.begin(), targets.end());
            }
        } else {
            // Više vozila: dodjela stanice najbližem vozilu uz 500m kaznu po stanici radi balansa opterećenja
            for (const auto& t : targets) {
                int bestV = 0;
                double bestScore = std::numeric_limits<double>::max();
                const auto& tNode = osmNodes()[t.nodeId];

                for (int v = 0; v < activeVehicleLimit; ++v) {
                    const auto& lastNode = osmNodes()[fleetRoutes[v].back().nodeId];
                    double dist = haversineMeters(lastNode.lat, lastNode.lng, tNode.lat, tNode.lng);
                    double loadPenalty = (fleetRoutes[v].size() - 1) * 500.0;
                    double score = dist + loadPenalty;
                    if (score < bestScore) {
                        bestScore = score;
                        bestV = v;
                    }
                }
                fleetRoutes[bestV].push_back(t);
            }
        }

        // 3. Računanje stvarnih cestovnih A* ruta za svako vozilo posebno
        const std::vector<std::string> palette = {
            "#00d2ff", "#00ff9d", "#f59e0b", "#ec4899", "#a855f7",
            "#38bdf8", "#fb7185", "#4ade80", "#facc15", "#f97316"
        };

        Json::Value paths(Json::arrayValue);
        Json::Value markers(Json::arrayValue);
        Json::Value fleetSummary(Json::arrayValue);

        // Marker za bazu (polazna tačka cijele flote)
        {
            Json::Value mk;
            mk["lat"] = waypoints[0].clickLat;
            mk["lng"] = waypoints[0].clickLng;
            mk["step"] = 0;
            mk["tier"] = waypoints[0].tier;
            mk["vehicle"] = 0;
            mk["title"] = "Baza (Start flote)";
            mk["info"] = "Polazna tacka za " + std::to_string(activeVehicleLimit) + " vozila";
            markers.append(mk);
        }

        double totalFleetMeters = 0.0;
        size_t totalNodes = 0;
        int failedSegments = 0;

        for (int v = 0; v < activeVehicleLimit; ++v) {
            const auto& routeWps = fleetRoutes[v];
            if (routeWps.size() < 2) continue;

            std::vector<long long> fullPath;
            double vMeters = 0.0;

            // Spajanje A* segmenata između uzastopnih stanica za vozilo v
            for (size_t i = 0; i + 1 < routeWps.size(); ++i) {
                double segMeters = 0.0;
                auto segPath = aStar(routeWps[i].nodeId, routeWps[i + 1].nodeId, tempC, blokiraniCvorovi, segMeters);
                if (segPath.empty()) {
                    failedSegments++;
                    continue;
                }
                vMeters += segMeters;
                if (fullPath.empty()) {
                    fullPath.insert(fullPath.end(), segPath.begin(), segPath.end());
                } else {
                    fullPath.insert(fullPath.end(), segPath.begin() + 1, segPath.end());
                }
            }

            if (!fullPath.empty()) {
    std::string color = palette[v % palette.size()];
    Json::Value routeObj;
    routeObj["vehicleId"] = v + 1;
    routeObj["color"] = color;
    routeObj["weight"] = (activeVehicleLimit > 10) ? 3 : 5;
    routeObj["opacity"] = (activeVehicleLimit > 10) ? 0.65 : 0.9;

    Json::Value coords(Json::arrayValue);
    for (long long id : fullPath) {
        Json::Value pt(Json::arrayValue);
        pt.append(osmNodes()[id].lat);
        pt.append(osmNodes()[id].lng);
        coords.append(pt);
    }
    routeObj["coords"] = coords;
    paths.append(routeObj);

    // Tip vozila i procjena trajanja smjene (limit 8h)
    bool isVelika = (fleetType == "large") ? true : (fleetType == "small" ? false : (v < 15));
    std::string tipVoz = isVelika ? "Velika" : "Mala";
    double BrzinaKmH = isVelika ? 10.0 : 6.0;

    double km = vMeters / 1000.0;
    double sati = km / BrzinaKmH;
    int ukupnoMin = static_cast<int>(std::round(sati * 60.0));
    int h = ukupnoMin / 60;
    int min = ukupnoMin % 60;
    bool uSmjeni = (sati <= 8.0);

    Json::Value fInfo;
    fInfo["id"] = v + 1;
    fInfo["type"] = tipVoz;
    fInfo["speedKmh"] = BrzinaKmH;
    fInfo["color"] = color;
    fInfo["stops"] = static_cast<int>(routeWps.size() - 1);

    char vBuf[32];
    std::snprintf(vBuf, sizeof(vBuf), "%.2f km", km);
    fInfo["distance"] = std::string(vBuf);

    char tBuf[32];
    std::snprintf(tBuf, sizeof(tBuf), "%dh %02dmin", h, min);
    fInfo["duration"] = std::string(tBuf);
    fInfo["withinShift"] = uSmjeni;

    fleetSummary.append(fInfo);
    totalFleetMeters += vMeters;
    totalNodes += fullPath.size();
}

            // Markeri za pojedinačne stanice koje čisti vozilo v
            for (size_t i = 1; i < routeWps.size(); ++i) {
                Json::Value mk;
                mk["lat"] = routeWps[i].clickLat;
                mk["lng"] = routeWps[i].clickLng;
                mk["step"] = static_cast<int>(i);
                mk["tier"] = routeWps[i].tier;
                mk["vehicle"] = v + 1;
                mk["title"] = "V" + std::to_string(v + 1) + " • Stanica " + std::to_string(i);
                mk["info"] = "Kliknuta kao #" + std::to_string(routeWps[i].originalIdx) +
                             " (Tier " + std::to_string(routeWps[i].tier) + ")";
                markers.append(mk);
            }
        }

        out["status"] = "ok";
        out["message"] = "Flota: " + std::to_string(activeVehicleLimit) + " vozila rasporedjeno na " +
            std::to_string(targets.size()) + " stanica" +
            (failedSegments > 0 ? (" • " + std::to_string(failedSegments) + " nedostupnih segmenata") : "");

        // Zbirne metrike za prikaz u vrhu aplikacije
        Json::Value metrics(Json::arrayValue);
        auto addMetric = [&](const std::string& label, const std::string& val) {
            Json::Value m;
            m["label"] = label;
            m["value"] = val;
            metrics.append(m);
        };
        char totBuf[32];
        std::snprintf(totBuf, sizeof(totBuf), "%.2f km", totalFleetMeters / 1000.0);
        addMetric("Ukupna udaljenost", std::string(totBuf));
        addMetric("Aktivnih vozila", std::to_string(activeVehicleLimit));
        addMetric("Stanica (ciljeva)", std::to_string(targets.size()));
        addMetric("Prosj. rizik leda", std::to_string(static_cast<int>(getrizikled(540.0, tempC) * 100)) + "%");

        out["metrics"] = metrics;
        out["markers"] = markers;
        out["paths"] = paths;
        out["fleet"] = fleetSummary;

        return out;
    }

    // Full-street coverage (Arc Routing): 15 velikih (arterije/secondary) + 10 malih (ostale ulice)
    static Json::Value rijesiCijeliGrad(const Json::Value& input) {
        Json::Value out;
        if (osmNodes().empty()) {
            out["status"] = "error";
            out["message"] = "OSM graf nije ucitan!";
            return out;
        }

        double tempC = -2.0;
        int largeCount = 15;
        int smallCount = 10;
        double depotLat = 43.8545; // PMF Sarajevo
        double depotLng = 18.3941;

        if (input.isMember("params")) {
            if (input["params"].isMember("tempC"))
                tempC = input["params"]["tempC"].asDouble();
            if (input["params"].isMember("largeCount"))
                largeCount = std::max(0, std::min(30, input["params"]["largeCount"].asInt()));
            if (input["params"].isMember("smallCount"))
                smallCount = std::max(0, std::min(30, input["params"]["smallCount"].asInt()));
        }
        if (input.isMember("points") && input["points"].size() >= 1) {
            depotLat = input["points"][0]["lat"].asDouble();
            depotLng = input["points"][0]["lng"].asDouble();
        }

        // Aktivne blokade
        std::unordered_set<long long> blokiraniCvorovi;
        if (input.isMember("blocked") && input["blocked"].isArray()) {
            for (const auto& b : input["blocked"]) {
                if (!b.isMember("lat") || !b.isMember("lng")) continue;
                double bLat = b["lat"].asDouble();
                double bLng = b["lng"].asDouble();
                double radiusM = b.isMember("radiusM") ? b["radiusM"].asDouble() : 50.0;
                for (const auto& [id, node] : osmNodes()) {
                    if (osmAdj().find(id) == osmAdj().end()) continue;
                    if (haversineMeters(bLat, bLng, node.lat, node.lng) <= radiusM) {
                        blokiraniCvorovi.insert(id);
                    }
                }
            }
        }

        long long depotId = nadjiNajbliziCvor(depotLat, depotLng);
        if (depotId == -1) {
            out["status"] = "error";
            out["message"] = "Nije moguce naci bazu u OSM grafu.";
            return out;
        }

        // Neusmjerena grana (u < v)
        struct EdgeKey {
            long long u, v;
            bool operator==(const EdgeKey& o) const { return u == o.u && v == o.v; }
        };
        struct EdgeKeyHash {
            size_t operator()(const EdgeKey& k) const {
                size_t h1 = std::hash<long long>{}(k.u);
                size_t h2 = std::hash<long long>{}(k.v);
                return h1 ^ (h2 + 0x9e3779b97f4a7c15ULL + (h1 << 6) + (h1 >> 2));
            }
        };
        auto makeKey = [](long long a, long long b) -> EdgeKey {
            return (a < b) ? EdgeKey{a, b} : EdgeKey{b, a};
        };

        struct TargetEdge {
            long long u, v;
            double weight;
            double faktor;
            bool isLarge;
        };

        // 1. Prikupi sve neusmjerene ulice iz grafa i podijeli na Velike (<= 1.3) i Male (> 1.3)
        std::unordered_set<EdgeKey, EdgeKeyHash> seen;
        std::vector<TargetEdge> largeEdges;
        std::vector<TargetEdge> smallEdges;

        for (const auto& [u, edges] : osmAdj()) {
            if (blokiraniCvorovi.count(u)) continue;
            for (const auto& e : edges) {
                if (blokiraniCvorovi.count(e.to)) continue;
                EdgeKey k = makeKey(u, e.to);
                if (seen.count(k)) continue;
                seen.insert(k);

                if (e.faktor <= 1.3) {
                    largeEdges.push_back({u, e.to, e.weight, e.faktor, true});
                } else {
                    smallEdges.push_back({u, e.to, e.weight, e.faktor, false});
                }
            }
        }

        Json::Value paths(Json::arrayValue);
        Json::Value fleetSummary(Json::arrayValue);
        Json::Value markers(Json::arrayValue);

        // Marker baze
        {
            Json::Value mk;
            mk["lat"] = depotLat;
            mk["lng"] = depotLng;
            mk["step"] = 0;
            mk["tier"] = 3;
            mk["vehicle"] = 0;
            mk["title"] = "Baza (PMF Sarajevo)";
            mk["info"] = "Start za " + std::to_string(largeCount) + " velikih + " + std::to_string(smallCount) + " malih vozila";
            markers.append(mk);
        }

        double totalLargeMeters = 0.0, totalSmallMeters = 0.0;
        size_t cleanedLarge = 0, cleanedSmall = 0;
        int nextVehicleId = 1;

        // Pomoćna lambda koja raspoređuje jednu flotu (veliku ili malu) po njenim ulicama
        auto runFleet = [&](const std::vector<TargetEdge>& pool, int count, bool isLarge, double speedKmh, double& totalMetersOut, size_t& cleanedOut) {
            if (count <= 0 || pool.empty()) return;
            static bool seeded = false;
            if(!seeded){
                std::srand(0);
            }

            std::unordered_set<EdgeKey, EdgeKeyHash> uncleaned;
            std::unordered_set<long long> activeNodes;
            for (const auto& te : pool) {
                uncleaned.insert(makeKey(te.u, te.v));
                activeNodes.insert(te.u);
                activeNodes.insert(te.v);
            }

            // Ograničenje smjene: 8 sati (Velike: 80 km, Male: 48 km)
            
            double maxMeters = speedKmh * 8.0 * 1000.0;
            double workLimit = maxMeters * 0.85;
            size_t startUncleaned = uncleaned.size();

            
            int maxShifts = 3;
            std::vector<bool> isBroken(count, false);
            for(int shift = 1; shift <= maxShifts && !uncleaned.empty(); ++shift){
            for (int i = 0; i < count && !uncleaned.empty(); ++i) {
                if(isBroken[i]) continue;
                std::vector<long long> fullPath;
                fullPath.push_back(depotId);
                long long cur = depotId;
                double vMeters = 0.0;
                int vCleanedEdges = 0;
                int deadFails = 0;
                int astarJumps = 0;
                bool broken = false;
                int nextBreakdownCheck = 0;
                if (!isLarge && shift== 1) {
                    static const std::vector<std::pair<double, double>> smallSectors = {
                        {43.8692, 18.4156}, // KCUS / Jezero
                        {43.8650, 18.4270}, // Hrastovi / Sedrenik
                        {43.8590, 18.4350}, // Stari Grad / Vratnik
                        {43.8535, 18.4250}, // Bistrik / Mahmutovac
                        {43.8485, 18.3950}, // Grbavica / Hrasno
                        {43.8486, 18.3664}, // Otoka / Dolac Malta
                        {43.8440, 18.3450}, // Alipašino / Nedžarići
                        {43.8316, 18.3435}, // Dobrinja
                        {43.8310, 18.3060}, // Ilidža
                        {43.8620, 18.3900}  // Pofalići / Velešići
                    };

                    auto [sLat, sLng] = smallSectors[i % smallSectors.size()];
                    long long startNode = nadjiNajbliziCvor(sLat, sLng);
                    if (startNode != -1 && startNode != cur) {
                        double segMeters = 0.0;
                        auto seg = aStar(cur, startNode, tempC, blokiraniCvorovi, segMeters);
                        if (!seg.empty()) {
                            for (size_t s = 0; s + 1 < seg.size(); ++s) {
                                EdgeKey ek = makeKey(seg[s], seg[s + 1]);
                                if (uncleaned.erase(ek)) vCleanedEdges++;
                                fullPath.push_back(seg[s + 1]);
                            }
                            vMeters += segMeters;
                            cur = startNode;
                        }
                    }
                    }
                    while (vMeters < workLimit && !uncleaned.empty() && deadFails < 5 && astarJumps < 200) {
                    // A) Prvo provjeri ima li direktno susjedne neočišćene ulice
                    if(fullPath.size() >= nextBreakdownCheck){
                        nextBreakdownCheck += 500;
                        if(std::rand() % 100 < 0.01){
                            broken = true;
                            isBroken[i] = true;
                            break;
                        }
                    }
                    long long bestNext = -1;
                    double bestWeight = 0.0;
                    for (const auto& e : osmAdj()[cur]) {
                        if (blokiraniCvorovi.count(e.to)) continue;
                        EdgeKey k = makeKey(cur, e.to);
                        if (uncleaned.count(k)) {
                            bestNext = e.to;
                            bestWeight = e.weight;
                            break;
                        }
                    }

                    if (bestNext != -1) {
                        uncleaned.erase(makeKey(cur, bestNext));
                        vCleanedEdges++;
                        vMeters += bestWeight;
                        cur = bestNext;
                        fullPath.push_back(cur);
                        deadFails = 0;
                        continue;
                    }

                    // B) Ako nema susjedne neočišćene ulice, nađi najbližu preostalu ulicu i poveži preko A*
                    long long targetNode = -1;
                    double bestDist = std::numeric_limits<double>::max();
                    const auto& cNode = osmNodes()[cur];

                    for (const auto& k : uncleaned) {
                        const auto& nu = osmNodes()[k.u];
                        double du = haversineMeters(cNode.lat, cNode.lng, nu.lat, nu.lng);
                        if (du < bestDist) {
                            bestDist = du;
                            targetNode = k.u;
                        }
                        const auto& nv = osmNodes()[k.v];
                        double dv = haversineMeters(cNode.lat, cNode.lng, nv.lat, nv.lng);
                        if (dv < bestDist) {
                            bestDist = dv;
                            targetNode = k.v;
                        }
                    }

                    if (targetNode == -1) break;

                    astarJumps++;
                    double segMeters = 0.0;
                    auto seg = aStar(cur, targetNode, tempC, blokiraniCvorovi, segMeters);
                    if (seg.empty()) {
                        // Ukloni nedostižne grane vezane uz ovaj čvor da se petlja ne vrti u krug
                        for (auto it = uncleaned.begin(); it != uncleaned.end(); ) {
                            if (it->u == targetNode || it->v == targetNode) it = uncleaned.erase(it);
                            else ++it;
                        }
                        deadFails++;
                        continue;
                    }

                    // Označi i sve ciljne ulice preko kojih smo usput prošli tokom A* transfera
                    for (size_t s = 0; s + 1 < seg.size(); ++s) {
                        EdgeKey ek = makeKey(seg[s], seg[s + 1]);
                        if (uncleaned.erase(ek)) vCleanedEdges++;
                        fullPath.push_back(seg[s + 1]);
                    }
                    vMeters += segMeters;
                    cur = targetNode;
                    deadFails = 0;
                }
            

                if(!broken && cur != depotId){
                    double backMeters = 0.0;
                    auto backSeg = aStar(cur, depotId, tempC, blokiraniCvorovi, backMeters);

                    if(!backSeg.empty()){
                        for(size_t s = 0; s+1 < backSeg.size(); ++s){
                            EdgeKey ek = makeKey(backSeg[s], backSeg[s+1]);
                            if(uncleaned.erase(ek)) vCleanedEdges++;
                            fullPath.push_back(backSeg[s+1]);
                        }
                        vMeters += backMeters;
                        cur = depotId;
                    }
                    
                    if(broken){
                        Json::Value mk;
                        mk["lat"] = osmNodes()[cur].lat,
                        mk["lng"] = osmNodes()[cur].lng,
                        mk["step"] = 0;
                        mk["tier"] = 1;
                        mk["vehicle"] = nextVehicleId;
                        mk["title"] = "🔧 KVAR: V" + std::to_string(nextVehicleId) + " (S" + std::to_string(shift) + ")";
                        mk["info"] = "Vozilo stalo nakon " + std::to_string(fullPath.size()) + " cvorova i iskljuceno iz daljih smjena.";
                    }
                }

                if (fullPath.size() < 2) continue;

                int vid = nextVehicleId++;
                std::string color = isLarge ? "#00d2ff" : "#f59e0b";

                Json::Value routeObj;
                routeObj["vehicleId"] = vid;
                routeObj["fleetType"] = isLarge ? "large" : "small";
                routeObj["color"] = color;
                routeObj["weight"] = isLarge ? 4 : 2;
                routeObj["opacity"] = isLarge ? 0.9 : 0.75;
                routeObj["shift"] = shift;
                routeObj["broken"] = broken;

                Json::Value coords(Json::arrayValue);
                for (long long nid : fullPath) {
                    Json::Value pt(Json::arrayValue);
                    pt.append(osmNodes()[nid].lat);
                    pt.append(osmNodes()[nid].lng);
                    coords.append(pt);
                }
                routeObj["coords"] = coords;
                paths.append(routeObj);

                double km = vMeters / 1000.0;
                double sati = km / speedKmh;
                int ukupnoMin = static_cast<int>(std::round(sati * 60.0));

                Json::Value fInfo;
                fInfo["id"] = vid;
                fInfo["type"] = isLarge ? "Velika" : "Mala";
                fInfo["speedKmh"] = speedKmh;
                fInfo["color"] = color;
                fInfo["stops"] = vCleanedEdges; // broj očišćenih uličnih segmenata
                fInfo["shift"] = shift;
                fInfo["broken"] = broken;

                char vBuf[32];
                std::snprintf(vBuf, sizeof(vBuf), "%.2f km", km);
                fInfo["distance"] = std::string(vBuf);

                char tBuf[32];
                std::snprintf(tBuf, sizeof(tBuf), "%dh %02dmin", ukupnoMin / 60, ukupnoMin % 60);
                fInfo["duration"] = std::string(tBuf);
                fInfo["withinShift"] = (sati <= 8.0);

                fleetSummary.append(fInfo);
                totalMetersOut += vMeters;
            }
        }

            cleanedOut = startUncleaned - uncleaned.size();
        };

        // Prvo male (da budu ispod u JSON nizu), onda velike (na vrhu)
        runFleet(smallEdges, smallCount, false, 6.0, totalSmallMeters, cleanedSmall);
        runFleet(largeEdges, largeCount, true, 10.0, totalLargeMeters, cleanedLarge);

        out["status"] = "ok";
        out["message"] = "Cijeli grad: Velike " + std::to_string(cleanedLarge) + "/" + std::to_string(largeEdges.size()) +
                         " ulica • Male " + std::to_string(cleanedSmall) + "/" + std::to_string(smallEdges.size()) + " ulica";

        Json::Value metrics(Json::arrayValue);
        auto addMetric = [&](const std::string& label, const std::string& val) {
            Json::Value m;
            m["label"] = label;
            m["value"] = val;
            metrics.append(m);
        };
        char totBuf[32];
        std::snprintf(totBuf, sizeof(totBuf), "%.1f km", (totalLargeMeters + totalSmallMeters) / 1000.0);
        addMetric("Ukupno pređeno", std::string(totBuf));
        addMetric("Glavne ulice (Velike)", std::to_string(cleanedLarge) + "/" + std::to_string(largeEdges.size()));
        addMetric("Sporedne ulice (Male)", std::to_string(cleanedSmall) + "/" + std::to_string(smallEdges.size()));
        addMetric("Prosj. rizik leda", std::to_string(static_cast<int>(getrizikled(540.0, tempC) * 100)) + "%");

        out["metrics"] = metrics;
        out["markers"] = markers;
        out["paths"] = paths;
        out["fleet"] = fleetSummary;
        return out;
    }

private:
    // Singleton mapa svih OSM čvorova u memoriji
    static std::unordered_map<long long, OsmNode>& osmNodes() {
        static std::unordered_map<long long, OsmNode> instance;
        return instance;
    }

    // Singleton lista susjedstva (graf cesta) u memoriji
    static std::unordered_map<long long, std::vector<OsmEdge>>& osmAdj() {
        static std::unordered_map<long long, std::vector<OsmEdge>> instance;
        return instance;
    }

    // Haversine formula za zračnu udaljenost (u metrima) između dvije GPS koordinate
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

    // Pronalazi najbliži povezani OSM čvor (raskrsnicu) zadatim koordinatama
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

    // A* pretraga najpovoljnije rute uz izbjegavanje blokiranih čvorova i penale za hladnoću/sporedne ulice
    static std::vector<long long> aStar(long long startId, long long goalId, double tempC, const std::unordered_set<long long>& blokiraniCvorovi, double& totalMeters) {
        if (blokiraniCvorovi.count(startId) || blokiraniCvorovi.count(goalId)) {
            totalMeters = 0.0;
            return {};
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
        int maxSteps = 20000;
        while (!pq.empty()) {
            if(--maxSteps <= 0) break;
            auto [f, current] = pq.top();
            pq.pop();

            double curH = haversineMeters(osmNodes()[current].lat, osmNodes()[current].lng,
                                          osmNodes()[goalId].lat, osmNodes()[goalId].lng);
            if (gScore.count(current) && f > gScore[current] + curH + 1e-6) continue;

            // Rekonstrukcija pronađene putanje i obračun stvarne dužine u metrima
            if (current == goalId) {
                std::vector<long long> path;
                for (long long tren = goalId; tren != startId; tren = cameFrom[tren]) {
                    path.push_back(tren);
                }
                path.push_back(startId);
                std::reverse(path.begin(), path.end());

                for (size_t i = 0; i + 1 < path.size(); ++i) {
                    ukUd += haversineMeters(
                        osmNodes()[path[i]].lat, osmNodes()[path[i]].lng,
                        osmNodes()[path[i + 1]].lat, osmNodes()[path[i + 1]].lng
                    );
                }
                totalMeters = ukUd;
                return path;
            }

            // Širenje susjeda uz preskakanje blokiranih zona
            for (const auto& edge : osmAdj()[current]) {
                if (blokiraniCvorovi.count(edge.to)) continue;
                double ef = edge.faktor;
                // Kad je temperatura <= 0°C, sporedne ulice dobijaju dodatni penal zbog rizika poledice
                if (tempC <= 0.0 && edge.faktor > 1.0) {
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