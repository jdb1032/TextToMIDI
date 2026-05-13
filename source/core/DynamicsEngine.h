#pragma once
#include "MusicTypes.h"
#include <vector>

class DynamicsEngine
{
public:
    std::vector<int> process(const std::vector<WordToken>& tokens);

private:
    static int clamp(int value, int low, int high);
};
