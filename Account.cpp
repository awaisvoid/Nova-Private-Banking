#include "Account.h"
#include <sstream>
#include <vector>
#include <iomanip>

Account::Account() : balance(0.0) {}

Account::Account(const std::string& accNum, const std::string& name, const std::string& mail,
                 const std::string& ph, const std::string& tier, const std::string& passHash,
                 double initialBalance, const std::string& created)
    : accountNumber(accNum), fullName(name), email(mail), phone(ph),
      accountTier(tier), passwordHash(passHash), balance(initialBalance), createdDate(created) {}

std::string Account::getAccountNumber() const { return accountNumber; }
std::string Account::getFullName() const { return fullName; }
std::string Account::getEmail() const { return email; }
std::string Account::getPhone() const { return phone; }
std::string Account::getAccountTier() const { return accountTier; }
std::string Account::getPasswordHash() const { return passwordHash; }
double Account::getBalance() const { return balance; }
std::string Account::getCreatedDate() const { return createdDate; }

void Account::setFullName(const std::string& name) { fullName = name; }
void Account::setEmail(const std::string& mail) { email = mail; }
void Account::setPhone(const std::string& ph) { phone = ph; }

void Account::deposit(double amount) {
    if (amount > 0.0) {
        balance += amount;
    }
}

bool Account::withdraw(double amount) {
    if (amount > 0.0 && balance >= amount) {
        balance -= amount;
        return true;
    }
    return false;
}

std::string Account::serialize() const {
    std::ostringstream oss;
    oss << accountNumber << "|"
        << fullName << "|"
        << email << "|"
        << phone << "|"
        << accountTier << "|"
        << passwordHash << "|"
        << std::fixed << std::setprecision(2) << balance << "|"
        << createdDate;
    return oss.str();
}

Account Account::deserialize(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, '|')) {
        parts.push_back(item);
    }
    if (parts.size() < 8) {
        return Account();
    }
    double bal = 0.0;
    try {
        bal = std::stod(parts[6]);
    } catch (...) {
        bal = 0.0;
    }
    return Account(parts[0], parts[1], parts[2], parts[3], parts[4], parts[5], bal, parts[7]);
}
