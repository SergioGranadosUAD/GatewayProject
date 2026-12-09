#include "session.hpp"
#include "iso8583_parser.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

using payment_gateway::ParsedMessage;
using payment_gateway::card_expiration_decision;

constexpr int kYear = 2026;

ParsedMessage request(const std::string& mti, const std::string& date,
                      const std::string& expiration, bool has_date = true,
                      bool has_expiration = true,
                      const std::string& processing_code = "000000") {
    ParsedMessage message{};
    message.mti = mti;
    message.present[3] = true;
    message.fields[3] = processing_code;
    if (has_date) {
        message.present[13] = true;
        message.fields[13] = date;
    }
    if (has_expiration) {
        message.present[14] = true;
        message.fields[14] = expiration;
    }
    return message;
}

void expect(const std::string& name, const ParsedMessage& message,
            const std::string& expected, int year = kYear) {
    const std::string actual = card_expiration_decision(message, year);
    if (actual != expected) {
        throw std::runtime_error(name + ": expected '" + expected +
                                 "', got '" + actual + "'");
    }
    std::cout << "PASS " << name << '\n';
}

} // namespace

int main() {
    try {
        expect("valid before expiration month",
               request("0100", "0515", "2606"), "");
        expect("valid through last day of expiration month",
               request("0200", "0630", "2606"), "");
        expect("expired after expiration month",
               request("0100", "0701", "2606"), "54");
        expect("expired in earlier year",
               request("0200", "0101", "2512"), "54");
        expect("expiration in next year",
               request("0200", "1201", "2701"), "");
        expect("authorization MTI variant",
               request("1100", "0701", "2606"), "54");
        expect("other request MTI with DE14",
               request("0300", "0701", "2606"), "54");
        expect("processing code does not affect rule",
               request("0100", "0701", "2606", true, true, "310000"),
               "54");

        expect("missing DE13",
               request("0100", "", "2606", false), "30");
        expect("invalid calendar date",
               request("0200", "0431", "2606"), "30");
        expect("invalid leap day",
               request("0100", "0229", "2606"), "30");
        expect("valid leap day in leap year",
               request("0100", "0229", "2402", true, true), "",
               2024);
        expect("nonnumeric expiration",
               request("0100", "0615", "26A6"), "30");
        expect("expiration month zero",
               request("0200", "0615", "2600"), "30");
        expect("expiration month thirteen",
               request("0200", "0615", "2613"), "30");

        expect("no DE14 keeps rule inactive",
               request("0100", "", "", false, false), "");
        expect("reversal request exempt",
               request("0400", "invalid", "2613"), "");
        expect("reversal advice exempt",
               request("0420", "invalid", "2613"), "");
        expect("authorization advice exempt",
               request("0120", "invalid", "2613"), "");
        expect("financial advice exempt",
               request("0220", "invalid", "2613"), "");
        expect("authorization response exempt",
               request("0110", "invalid", "2613"), "");
        expect("financial response exempt",
               request("0210", "invalid", "2613"), "");

        std::cout << "RB01: 22 unit cases passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "RB01 unit test failure: " << error.what() << '\n';
        return 1;
    }
}
