#include "Transaction.h"
#include <sstream>
#include <vector>
#include <iomanip>

Transaction::Transaction() : amount(0.0), balanceAfter(0.0) {}

Transaction::Transaction(const std::string& txId, const std::string& accNum, const std::string& txType,
                         double amt, double balAfter, const std::string& counter,
                         const std::string& txNote, const std::string& timeStr)
    : transactionId(txId), accountNumber(accNum), type(txType), amount(amt),
      balanceAfter(balAfter), counterparty(counter), note(txNote), timestamp(timeStr) {}

std::string Transaction::getTransactionId() const { return transactionId; }
std::string Transaction::getAccountNumber() const { return accountNumber; }
std::string Transaction::getType() const { return type; }
double Transaction::getAmount() const { return amount; }
double Transaction::getBalanceAfter() const { return balanceAfter; }
std::string Transaction::getCounterparty() const { return counterparty; }
std::string Transaction::getNote() const { return note; }
std::string Transaction::getTimestamp() const { return timestamp; }

std::string Transaction::serialize() const {
    std::ostringstream oss;
    oss << transactionId << "|"
        << accountNumber << "|"
        << type << "|"
        << std::fixed << std::setprecision(2) << amount << "|"
        << std::fixed << std::setprecision(2) << balanceAfter << "|"
        << counterparty << "|"
        << note << "|"
        << timestamp;
    return oss.str();
}

Transaction Transaction::deserialize(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, '|')) {
        parts.push_back(item);
    }
    if (parts.size() < 8) {
        return Transaction();
    }
    double amt = 0.0;
    double bal = 0.0;
    try {
        amt = std::stod(parts[3]);
        bal = std::stod(parts[4]);
    } catch (...) {}
    return Transaction(parts[0], parts[1], parts[2], amt, bal, parts[5], parts[6], parts[7]);
}
