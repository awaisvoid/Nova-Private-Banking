#pragma once
#include <string>

class Account {
private:
    std::string accountNumber;
    std::string fullName;
    std::string email;
    std::string phone;
    std::string accountTier;
    std::string passwordHash;
    double balance;
    std::string createdDate;

public:
    Account();
    Account(const std::string& accNum, const std::string& name, const std::string& mail,
            const std::string& ph, const std::string& tier, const std::string& passHash,
            double initialBalance, const std::string& created);

    // Getters
    std::string getAccountNumber() const;
    std::string getFullName() const;
    std::string getEmail() const;
    std::string getPhone() const;
    std::string getAccountTier() const;
    std::string getPasswordHash() const;
    double getBalance() const;
    std::string getCreatedDate() const;

    // Setters & Mutators
    void setFullName(const std::string& name);
    void setEmail(const std::string& mail);
    void setPhone(const std::string& ph);
    void deposit(double amount);
    bool withdraw(double amount);

    // Serialization
    std::string serialize() const;
    static Account deserialize(const std::string& line);
};
