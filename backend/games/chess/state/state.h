#include <memory>
#include <string>
#include <vector>

class UciEngine;

enum class GameStatus
{
    Active,
    UserGaveUp,
    Finished
};

struct GameState
{
    std::string gameId;
    std::string playerColor{"white"};
    std::string engineColor{"black"};
    GameStatus status{GameStatus::Active};
    std::string result{"in_progress"};
    std::vector<std::string> moves;
    std::unique_ptr<UciEngine> engine;
};
