// Works in a folder of its own, next to the test. Uses no internet.
#include "app/rates_keeper.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"

namespace fs = std::filesystem;
using mll::RatesKeeper;

namespace {

const fs::path kFolder = "rates_keeper_test_data";
const fs::path kFile = kFolder / "exchange-rates.json";

/// Takes the place of the internet: answers when the test wants.
struct Service {
    std::vector<std::function<void(std::optional<std::string>)>> waiting;

    RatesKeeper make_keeper() {
        return RatesKeeper(kFolder.string() + "/",
                           [this](const std::string& address, auto on_done) {
                               CHECK(address == mll::ExchangeRates::kAddress);
                               waiting.push_back(std::move(on_done));
                           });
    }
};

std::string rates(double dollars, long long next_update) {
    return R"({"result":"success","time_last_update_unix":1700000000,"time_next_update_unix":)" +
           std::to_string(next_update) + R"(,"base_code":"EUR","rates":{"EUR":1,"USD":)" +
           std::to_string(dollars) + "}}";
}

double dollars(const RatesKeeper& keeper) {
    return keeper.rates().convert(1, "EUR", "USD").value_or(0);
}

}  // namespace

int main() {
    constexpr long long kLongAgo = 1700086400;
    constexpr long long kFarAway = 32503680000;
    fs::remove_all(kFolder);
    fs::create_directories(kFolder);
    int changes = 0;
    const auto count = [&] { ++changes; };

    // The first time. One question is enough, also when the menu opens again.
    Service service;
    RatesKeeper keeper = service.make_keeper();
    keeper.load();
    keeper.update_if_old(count);
    keeper.update_if_old(count);
    CHECK(service.waiting.size() == 1);
    service.waiting.back()(rates(1.25, kLongAgo));
    CHECK(changes == 1 && dollars(keeper) == 1.25);

    // Old rates are kept until good new ones come.
    RatesKeeper next = service.make_keeper();
    next.load();
    CHECK(dollars(next) == 1.25);
    next.update_if_old(count);
    CHECK(service.waiting.size() == 2);
    for (const std::optional<std::string>& bad :
         {std::optional<std::string>(), std::optional<std::string>("<html>"),
          std::optional<std::string>(rates(0, kFarAway))}) {
        service.waiting.back()(bad);
        CHECK(changes == 1 && dollars(next) == 1.25);
    }
    service.waiting.back()(rates(1.5, kFarAway));
    CHECK(changes == 2 && dollars(next) == 1.5);

    // Fresh rates need no internet. A damaged file does.
    RatesKeeper fresh = service.make_keeper();
    fresh.load();
    fresh.update_if_old(count);
    CHECK(service.waiting.size() == 2 && dollars(fresh) == 1.5);
    std::ofstream(kFile) << "damaged";
    RatesKeeper damaged = service.make_keeper();
    damaged.load();
    CHECK(dollars(damaged) == 0);
    damaged.update_if_old(count);
    CHECK(service.waiting.size() == 3);

    fs::remove_all(kFolder);
    return 0;
}
