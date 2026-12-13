#pragma once
#include <string>

class Transaction {
private:
    std::string transactionId;
    std::string accountNumber;
    std::string type;          // "DEPOSIT", "WITHDRAWAL", "TRANSFER_OUT", "TRANSFER_IN"
    double amount;
    double balanceAfter;
    std::string counterparty;  // Account number or description
    std::string note;
    std::string timestamp;

public:
    Transaction();
    Transaction(const std::string& txId, const std::string& accNum, const std::string& txType,
                double amt, double balAfter, const std::string& counter,
                const std::string& txNote, const std::string& timeStr);

    std::string getTransactionId() const;
    std::string getAccountNumber() const;
    std::string getType() const;
    double getAmount() const;
    double getBalanceAfter() const;
    std::string getCounterparty() const;
    std::string getNote() const;
    std::string getTimestamp() const;

    std::string serialize() const;
    static Transaction deserialize(const std::string& line);
};
