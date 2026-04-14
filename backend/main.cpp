#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <memory>
#include <algorithm>
#include <exception>
#include <sstream>
#include <ctime>

#pragma comment(lib, "ws2_32.lib")

// --- External JSON dependency ---
#include "json.hpp"
using json = nlohmann::json;

// --- Exception Handling (TOPIC: EXCEPTIONS) ---
class InvalidMoveException : public std::exception {
    std::string message;
public:
    InvalidMoveException(const std::string& msg) : message(msg) {}
    const char* what() const noexcept override { return message.c_str(); }
};

// --- Board Class (TOPIC: CLASSES AND OBJECTS) ---
class Board {
private:
    char grid[9];
public:
    Board() { this->reset(); } // TOPIC: THIS POINTER
    void reset() { for(int i=0; i<9; i++) grid[i] = ' '; }
    
    char checkWinner() const {
        int wins[8][3] = {{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
        for(auto& p : wins) {
            if(grid[p[0]] != ' ' && grid[p[0]] == grid[p[1]] && grid[p[1]] == grid[p[2]]) return grid[p[0]];
        }
        for(int i=0; i<9; i++) if(grid[i] == ' ') return ' ';
        return 'D';
    }

    void move(int idx, char s) {
        if(idx < 0 || idx > 8) throw InvalidMoveException("Out of bounds!");
        if(grid[idx] != ' ') throw InvalidMoveException("Already filled!");
        grid[idx] = s;
    }

    // TOPIC: FRIEND FUNCTION
    friend void to_json(json& j, const Board& b);
};

void to_json(json& j, const Board& b) {
    std::vector<std::string> rows;
    for(int i=0; i<3; i++) {
        std::string row = ""; 
        for(int j=0; j<3; j++) row += b.grid[i*3 + j];
        rows.push_back(row);
    }
    j = json{{"grid", rows}};
}

// TOPIC: INHERITANCE AND VIRTUAL FUNCTIONS
class Player {
protected:
    char symbol;
    std::string name;
public:
    Player(std::string n, char s) : symbol(s), name(n) {}
    virtual ~Player() {} // VIRTUAL DESTRUCTOR
    char getSymbol() const { return symbol; }
    std::string getName() const { return name; }
    virtual int getBestMove(const Board& b) = 0; // PURE VIRTUAL
};

class HumanPlayer : public Player {
public:
    HumanPlayer(std::string n, char s) : Player(n, s) {}
    int getBestMove(const Board& b) override { return -1; }
};

class EasyAIPlayer : public Player {
public:
    EasyAIPlayer(std::string n, char s) : Player(n, s) {}
    int getBestMove(const Board& b) override {
        std::vector<int> moves;
        for(int i=0; i<9; i++) {
            Board temp = b;
            try { temp.move(i, symbol); moves.push_back(i); } catch(...) {}
        }
        if(moves.empty()) return -1;
        return moves[rand() % moves.size()];
    }
};

class SmartAIPlayer : public Player {
public:
    SmartAIPlayer(std::string n, char s) : Player(n, s) {}
    
    int minimax(Board b, bool isMax) {
        char win = b.checkWinner();
        if(win == symbol) return 10;
        if(win != ' ' && win != 'D') return -10;
        if(win == 'D') return 0;
        
        int best = isMax ? -1000 : 1000;
        for(int i=0; i<9; i++) {
            Board temp = b;
            try {
                temp.move(i, isMax ? symbol : (symbol == 'X' ? 'O' : 'X'));
                int score = minimax(temp, !isMax);
                best = isMax ? std::max(best, score) : std::min(best, score);
            } catch(...) {}
        }
        return best;
    }

    int getBestMove(const Board& b) override {
        int best = -1000, move = -1;
        for(int i=0; i<9; i++) {
            Board temp = b;
            try {
                temp.move(i, symbol);
                int score = minimax(temp, false);
                if(score > best) { best = score; move = i; }
            } catch(...) {}
        }
        return move;
    }
};

class ScoreManager {
    std::string file;
public:
    ScoreManager(std::string f) : file(f) {}
    void save(std::string w) {
        if(w == "Draw") return;
        json s = load(); s[w] = s.value(w, 0) + 1;
        std::ofstream o(file); o << s.dump(4);
    }
    json load() {
        std::ifstream i(file); json j;
        if(i.peek() == std::ifstream::traits_type::eof()) return json::object();
        try { i >> j; } catch(...) {}
        return j;
    }
};

class GameEngine {
    Board board;
    std::unique_ptr<Player> p1, p2;
    Player* current;
    ScoreManager sm;
public:
    GameEngine() : sm("scores.json") { 
        srand(time(0));
        reset("PvP", "Surfer 1", "Surfer 2", "Hard"); 
    }
    void reset(std::string mode, std::string n1, std::string n2, std::string diff) {
        board.reset();
        p1 = std::make_unique<HumanPlayer>(n1, 'X');
        if(mode == "PvAI") {
            if(diff == "Easy") p2 = std::make_unique<EasyAIPlayer>(n2, 'O');
            else p2 = std::make_unique<SmartAIPlayer>(n2, 'O');
        } else {
            p2 = std::make_unique<HumanPlayer>(n2, 'O');
        }
        current = p1.get();
    }
    json move(int idx) {
        try {
            board.move(idx, current->getSymbol());
            char win = board.checkWinner();
            if(win != ' ') {
                if(win != 'D') sm.save(current->getName());
                return getStatus(win == 'D' ? "Draw" : current->getName() + " Won!");
            }
            current = (current == p1.get() ? p2.get() : p1.get());
            if(dynamic_cast<EasyAIPlayer*>(current) || dynamic_cast<SmartAIPlayer*>(current)) {
                int aiIdx = current->getBestMove(board);
                if(aiIdx != -1) return move(aiIdx);
            }
            return getStatus();
        } catch(const InvalidMoveException& e) { return {{"error", e.what()}}; }
    }
    json getStatus(std::string s = "Ongoing") {
        json j; to_json(j, board);
        j["status"] = s; j["currentPlayer"] = current->getName(); j["scores"] = sm.load();
        return j;
    }
};

void startServer() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in serverAddr = {0};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    bind(listenSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(listenSocket, SOMAXCONN);

    GameEngine engine;
    std::cout << ">>> Tic Tac Toe C++ Backend Running at http://localhost:8080 <<<" << std::endl;

    while(true) {
        SOCKET clientSocket = accept(listenSocket, NULL, NULL);
        char buffer[8192] = {0};
        recv(clientSocket, buffer, 8192, 0);
        std::string req(buffer);

        if(req.find("GET /status") != std::string::npos) {
            std::string body = engine.getStatus().dump();
            std::string headers = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n";
            send(clientSocket, headers.c_str(), headers.size(), 0);
            send(clientSocket, body.c_str(), body.size(), 0);
        } else if(req.find("POST /move") != std::string::npos) {
            size_t bodyPos = req.find("\r\n\r\n") + 4;
            auto j = json::parse(req.substr(bodyPos));
            std::string body = engine.move(j["index"]).dump();
            std::string headers = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n";
            send(clientSocket, headers.c_str(), headers.size(), 0);
            send(clientSocket, body.c_str(), body.size(), 0);
        } else if(req.find("POST /reset") != std::string::npos) {
            size_t bodyPos = req.find("\r\n\r\n") + 4;
            auto j = json::parse(req.substr(bodyPos));
            engine.reset(j.value("mode", "PvP"), j.value("p1", "Surfer 1"), j.value("p2", "Surfer 2"), j.value("difficulty", "Hard"));
            std::string body = engine.getStatus().dump();
            std::string headers = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n";
            send(clientSocket, headers.c_str(), headers.size(), 0);
            send(clientSocket, body.c_str(), body.size(), 0);
        } else if(req.find("GET /") != std::string::npos) {
            std::string path = "frontend/index.html";
            if(req.find("GET /game.html") != std::string::npos) path = "frontend/game.html";
            else if(req.find("GET /style.css") != std::string::npos) path = "frontend/style.css";
            else if(req.find("GET /script.js") != std::string::npos) path = "frontend/script.js";
            
            std::ifstream f(path);
            if(!f.is_open()) {
                std::string headers = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
                send(clientSocket, headers.c_str(), headers.size(), 0);
            } else {
                std::stringstream ss; ss << f.rdbuf();
                std::string content = ss.str();
                std::string contentType = "text/html";
                if(path.find(".css") != std::string::npos) contentType = "text/css";
                else if(path.find(".js") != std::string::npos) contentType = "application/javascript";
                
                std::string headers = "HTTP/1.1 200 OK\r\nContent-Type: " + contentType + "\r\nContent-Length: " + std::to_string(content.size()) + "\r\nAccess-Control-Allow-Origin: *\r\n\r\n";
                send(clientSocket, headers.c_str(), headers.size(), 0);
                send(clientSocket, content.c_str(), content.size(), 0);
            }
        }
        closesocket(clientSocket);
    }
    WSACleanup();
}

int main() {
    startServer();
    return 0;
}
