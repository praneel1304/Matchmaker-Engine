#pragma once
#include <map>
#include<iostream>
#include <vector>
#include <string>
#include <chrono>
#include <optional>
#include <unordered_map>
#include <shared_mutex>
#include <sw/redis++/redis++.h>

using namespace std;

struct Player {
    string id;
    int mmr;
    string region;
    chrono::steady_clock::time_point join_time;
    
    Player(string id, int mmr, string region)
        : id(move(id))
        , mmr(mmr)
        , region(move(region))
        , join_time(chrono::steady_clock::now()){}
    Player() : id(""), mmr(0), region(""), join_time(std::chrono::steady_clock::now()) {}
};

struct Match {
    vector<Player> team1;
    vector<Player> team2;
};

class MatchmakingEngine {
    
public:
    MatchmakingEngine() : redis_("tcp://127.0.0.1:6379") {
        try{
            vector<pair<string,double>> saved_players;
            redis_.zrange("match_queue",0,-1,back_inserter(saved_players));
            for(const auto&player:saved_players){
             string id = player.first;
            int mmr =static_cast<int>(player.second);  
            Player p(id, mmr, "default"); 
            queue_.insert({mmr, p});
            player_mmr_map_[id] = mmr;}
            if (!saved_players.empty()) {
            cout << "Hydration successful. Recovered " <<saved_players.size() << " players from Redis." << endl;
        }
        }catch (const sw::redis::Error& e) {
        cout<< "Hydration failed: " << e.what() << endl;
    }



    };
~MatchmakingEngine() {
    flush_buffer();
}
    void add_player(const string& id, int mmr, const string& region);
    void remove_player(const string& id);
    void flush_buffer();
    vector<Match> find_matches(int mmr_range = 150);
    int queue_size() const;
    

private:
    unordered_map<string, int> player_mmr_map_;
    multimap<int, Player> queue_;
    mutable std::shared_mutex engine_mutex;
    void no_lock_remove_player(const string& id);
    sw::redis::Redis redis_;
    vector<Player> buffer;
int batch_size = 2000;
};