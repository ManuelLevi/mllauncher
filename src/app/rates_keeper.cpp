#include "app/rates_keeper.hpp"

#include <SDL3/SDL.h>

#include <utility>

#include "app/text_file.hpp"

namespace mll {
namespace {

/// The service asks not to be called in quick succession.
constexpr std::chrono::minutes kWaitBetweenTries(10);

}  // namespace

RatesKeeper::RatesKeeper(const std::string& data_folder, Download download)
    : file_(data_folder + "exchange-rates.json"), download_(std::move(download)) {}

void RatesKeeper::load() {
    if (const auto json = read_text_file(file_)) {
        rates_ = ExchangeRates::parse(*json).value_or(ExchangeRates());
    }
}

void RatesKeeper::update_if_old(std::function<void()> on_change) {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    if (now < rates_.next_update() || now < next_try_) {
        return;
    }
    next_try_ = now + kWaitBetweenTries;
    download_(std::string(ExchangeRates::kAddress),
              [this, on_change = std::move(on_change)](std::optional<std::string> json) {
                  if (receive(json)) {
                      on_change();
                  }
              });
}

bool RatesKeeper::receive(const std::optional<std::string>& json) {
    const auto rates = json ? ExchangeRates::parse(*json) : std::nullopt;
    if (!rates) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not fetch the exchange rates");
        return false;
    }
    rates_ = *rates;
    if (!SDL_SaveFile(file_.c_str(), json->data(), json->size())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the exchange rates: %s",
                    SDL_GetError());
    }
    return true;
}

}  // namespace mll
