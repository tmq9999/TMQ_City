#pragma once

#include <array>
#include <string>

namespace TMQ
{
class Simulation;
inline constexpr int ChapterCount = 6;

struct Chronicle
{
    // Decisions are also the source of truth for the policy modifiers.
    // Only a contiguous prefix may be recorded. A zero is still undecided.
    std::array<int, ChapterCount> choices{};
    std::array<int, ChapterCount> dates{-1,-1,-1,-1,-1,-1};
};

struct Resolution
{
    std::string title, effect, response;
    int cost = 0;
};

struct Chapter
{
    std::string title, voice, narrative;
    std::array<Resolution, 2> options;
};

Chapter ReadChapter(const Simulation& city, int chapter);
std::string EndingTitle(const Simulation& city);
std::string EndingText(const Simulation& city);
}

