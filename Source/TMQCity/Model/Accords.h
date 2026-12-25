#pragma once

#include <string>

namespace TMQ
{
class Simulation;

struct Accord
{
    std::string regionId;
    int progress = 0;
};

struct TreatyOffer
{
    std::string title, story, requirements, obstacle;
    int fee = 0, months = 0;
};

// For an active partner, obstacle describes what is holding up the next month.
// The fee is checked only before signing. Failed actions leave the city untouched.
TreatyOffer DescribeTreaty(const Simulation& city, const std::string& id);
std::string BeginTreaty(Simulation& city, const std::string& id);
std::string WithdrawTreaty(Simulation& city);
void AdvanceTreaty(Simulation& city);
}
