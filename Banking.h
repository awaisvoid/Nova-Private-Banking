#pragma once
#include "Account.h"
#include "Transaction.h"
#include <vector>
#include <string>

struct OperationResult {
    bool success;
    std::string message;
};

class BankingSystem {
private:
    std::vector<Account> accounts;
    std::vector<Transaction> transactions;
    int currentUserIndex;
    std::string dataDirectory;
    std::string accountsFilePath;
    std::string transactionsFilePath;

    std::string hashPassword(const std::string& password) const;
    std::string getCurrentTimestamp() const;
    std::string getCurrentDate() const;
    std::string generateAccountNumber() const;
    std::string generateTransactionId() const;
    std::string sanitizeInput(const std::string& input) const;
    void resolveDataDirectory();
    void seedDemoDataIfEmpty();

public:
    BankingSystem();

    void loadData();
    void saveData() const;

    // Authentication & Registration
    OperationResult registerUser(const std::string& fullName, const std::string& email,
                                 const std::string& phone, const std::string& password,
                                 const std::string& confirmPassword, const std::string& tier,
                                 double initialDeposit, std::string& outAccountNumber);
    OperationResult login(const std::string& identifier, const std::string& password);
    void logout();
    bool isLoggedIn() const;

    // Current User Queries
    const Account* getCurrentAccount() const;
    std::vector<Transaction> getCurrentUserTransactions() const;

    // Core Banking Operations
    OperationResult deposit(double amount, const std::string& note);
    OperationResult withdraw(double amount, const std::string& note);
    OperationResult transfer(const std::string& targetAccountNumber, double amount, const std::string& note);
    OperationResult updateProfile(const std::string& fullName, const std::string& email, const std::string& phone);

    // Formatting Helpers
    static std::string formatCurrency(double amount);
    static bool parseAmount(const std::string& str, double& outAmount);
};
