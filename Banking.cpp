#include "Banking.h"
#include <windows.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <cctype>

BankingSystem::BankingSystem() : currentUserIndex(-1) {
    resolveDataDirectory();
    loadData();
}

void BankingSystem::resolveDataDirectory() {
    wchar_t exePath[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    std::wstring wPath(exePath);
    size_t pos = wPath.find_last_of(L"\\/");
    std::wstring baseDir = (pos != std::wstring::npos) ? wPath.substr(0, pos) : L".";

    // Check if running from x64/Debug or Debug inside the project directory
    std::wstring candidate1 = baseDir + L"\\Data";
    std::wstring candidate2 = baseDir + L"\\..\\Data";
    std::wstring candidate3 = baseDir + L"\\..\\..\\Data";

    DWORD attr1 = GetFileAttributesW(candidate1.c_str());
    DWORD attr2 = GetFileAttributesW(candidate2.c_str());
    DWORD attr3 = GetFileAttributesW(candidate3.c_str());

    std::wstring chosenDir;
    if (attr3 != INVALID_FILE_ATTRIBUTES && (attr3 & FILE_ATTRIBUTE_DIRECTORY)) {
        chosenDir = candidate3;
    } else if (attr2 != INVALID_FILE_ATTRIBUTES && (attr2 & FILE_ATTRIBUTE_DIRECTORY)) {
        chosenDir = candidate2;
    } else {
        chosenDir = candidate1;
        CreateDirectoryW(chosenDir.c_str(), NULL);
    }

    int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, chosenDir.c_str(), -1, NULL, 0, NULL, NULL);
    std::string utf8Dir(sizeNeeded - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, chosenDir.c_str(), -1, &utf8Dir[0], sizeNeeded, NULL, NULL);

    dataDirectory = utf8Dir;
    accountsFilePath = dataDirectory + "\\accounts.dat";
    transactionsFilePath = dataDirectory + "\\transactions.dat";
}

std::string BankingSystem::hashPassword(const std::string& password) const {
    // FNV-1a 64-bit salted hash for deterministic C++ persistence
    uint64_t hash = 14695981039346656037ULL;
    std::string salted = "NOVA_PRIVATE_VAULT_2026_" + password;
    for (unsigned char c : salted) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << hash;
    return oss.str();
}

std::string BankingSystem::getCurrentTimestamp() const {
    std::time_t now = std::time(nullptr);
    std::tm tmLocal;
    localtime_s(&tmLocal, &now);
    std::ostringstream oss;
    oss << std::put_time(&tmLocal, "%Y-%m-%d %H:%M");
    return oss.str();
}

std::string BankingSystem::getCurrentDate() const {
    std::time_t now = std::time(nullptr);
    std::tm tmLocal;
    localtime_s(&tmLocal, &now);
    std::ostringstream oss;
    oss << std::put_time(&tmLocal, "%Y-%m-%d");
    return oss.str();
}

std::string BankingSystem::generateAccountNumber() const {
    int nextSeq = 1001 + static_cast<int>(accounts.size());
    while (true) {
        std::ostringstream oss;
        oss << "NPB-" << std::setw(6) << std::setfill('0') << nextSeq;
        std::string candidate = oss.str();
        bool exists = false;
        for (const auto& acc : accounts) {
            if (acc.getAccountNumber() == candidate) {
                exists = true;
                break;
            }
        }
        if (!exists) return candidate;
        nextSeq++;
    }
}

std::string BankingSystem::generateTransactionId() const {
    int nextSeq = 10001 + static_cast<int>(transactions.size());
    std::ostringstream oss;
    oss << "TXN-" << std::setw(6) << std::setfill('0') << nextSeq;
    return oss.str();
}

bool isValidPersonName(const std::string& name) {
    if (name.length() < 2) return false;
    int letterCount = 0;
    for (unsigned char c : name) {
        if (std::isalpha(c)) {
            letterCount++;
        } else if (c != ' ' && c != '-' && c != '\'' && c != '.') {
            return false;
        }
    }
    return letterCount >= 2;
}

bool isValidPhoneNumber(const std::string& phone) {
    if (phone.empty()) return false;
    int digitCount = 0;
    for (unsigned char c : phone) {
        if (std::isdigit(c)) {
            digitCount++;
        } else if (c != ' ' && c != '-' && c != '+' && c != '(' && c != ')') {
            return false;
        }
    }
    return digitCount >= 7 && digitCount <= 15;
}

std::string BankingSystem::sanitizeInput(const std::string& input) const {
    std::string clean = input;
    for (char& c : clean) {
        if (c == '|' || c == '\n' || c == '\r') {
            c = ' ';
        }
    }
    size_t start = clean.find_first_not_of(" \t");
    if (start == std::string::npos) return "";
    size_t end = clean.find_last_not_of(" \t");
    return clean.substr(start, end - start + 1);
}

void BankingSystem::seedDemoDataIfEmpty() {
    if (!accounts.empty()) return;

    // Seed two ready-to-test private banking accounts so transfers & login work immediately
    Account demo1("NPB-001001", "Alexander Sterling", "sterling@novaprivate.com",
                  "+1 (212) 555-0194", "Obsidian Private Wealth",
                  hashPassword("Nova1234"), 125000.00, "2026-01-15");
    Account demo2("NPB-001002", "Victoria Vance", "vance@novaprivate.com",
                  "+1 (212) 555-0148", "Champagne Reserve",
                  hashPassword("Nova1234"), 84500.00, "2026-02-04");

    accounts.push_back(demo1);
    accounts.push_back(demo2);

    transactions.emplace_back("TXN-010001", "NPB-001001", "DEPOSIT", 125000.00, 125000.00,
                              "Initial Wire", "Private Wealth Onboarding Deposit", "2026-01-15 09:30");
    transactions.emplace_back("TXN-010002", "NPB-001002", "DEPOSIT", 84500.00, 84500.00,
                              "Initial Wire", "Reserve Portfolio Activation", "2026-02-04 14:15");
    saveData();
}

void BankingSystem::loadData() {
    accounts.clear();
    transactions.clear();

    std::ifstream accIn(accountsFilePath);
    if (accIn.is_open()) {
        std::string line;
        while (std::getline(accIn, line)) {
            if (!line.empty()) {
                Account acc = Account::deserialize(line);
                if (!acc.getAccountNumber().empty()) {
                    accounts.push_back(acc);
                }
            }
        }
        accIn.close();
    }

    std::ifstream txIn(transactionsFilePath);
    if (txIn.is_open()) {
        std::string line;
        while (std::getline(txIn, line)) {
            if (!line.empty()) {
                Transaction tx = Transaction::deserialize(line);
                if (!tx.getTransactionId().empty()) {
                    transactions.push_back(tx);
                }
            }
        }
        txIn.close();
    }

    seedDemoDataIfEmpty();
}

void BankingSystem::saveData() const {
    std::ofstream accOut(accountsFilePath, std::ios::trunc);
    if (accOut.is_open()) {
        for (const auto& acc : accounts) {
            accOut << acc.serialize() << "\n";
        }
        accOut.close();
    }

    std::ofstream txOut(transactionsFilePath, std::ios::trunc);
    if (txOut.is_open()) {
        for (const auto& tx : transactions) {
            txOut << tx.serialize() << "\n";
        }
        txOut.close();
    }
}

OperationResult BankingSystem::registerUser(const std::string& fullName, const std::string& email,
                                            const std::string& phone, const std::string& password,
                                            const std::string& confirmPassword, const std::string& tier,
                                            double initialDeposit, std::string& outAccountNumber) {
    std::string cleanName = sanitizeInput(fullName);
    std::string cleanEmail = sanitizeInput(email);
    std::string cleanPhone = sanitizeInput(phone);
    std::string cleanTier = sanitizeInput(tier);
    if (cleanTier.empty()) cleanTier = "Obsidian Private";

    if (!isValidPersonName(cleanName)) {
        return { false, "Full legal name can only contain letters and spaces (no numbers or symbols)." };
    }
    if (cleanEmail.find('@') == std::string::npos || cleanEmail.find('.') == std::string::npos) {
        return { false, "Please enter a valid email address." };
    }
    if (!isValidPhoneNumber(cleanPhone)) {
        return { false, "Phone number can only contain digits (at least 7 digits; no letters)." };
    }
    if (password.length() < 6) {
        return { false, "Security passcode must be at least 6 characters long." };
    }
    if (password != confirmPassword) {
        return { false, "Passcode and confirmation passcode do not match." };
    }
    if (initialDeposit < 0.0 || initialDeposit > 100000000.0) {
        return { false, "Initial deposit must be between $0.00 and $100,000,000.00." };
    }

    for (const auto& acc : accounts) {
        std::string existingEmail = acc.getEmail();
        std::string newEmail = cleanEmail;
        std::transform(existingEmail.begin(), existingEmail.end(), existingEmail.begin(), ::tolower);
        std::transform(newEmail.begin(), newEmail.end(), newEmail.begin(), ::tolower);
        if (existingEmail == newEmail) {
            return { false, "An account with this email address already exists." };
        }
    }

    std::string newAccNum = generateAccountNumber();
    std::string today = getCurrentDate();
    Account newAccount(newAccNum, cleanName, cleanEmail, cleanPhone, cleanTier,
                       hashPassword(password), initialDeposit, today);
    accounts.push_back(newAccount);

    if (initialDeposit > 0.0) {
        transactions.emplace_back(generateTransactionId(), newAccNum, "DEPOSIT",
                                  initialDeposit, initialDeposit, "Opening Deposit",
                                  "Initial Account Funding", getCurrentTimestamp());
    }

    saveData();
    outAccountNumber = newAccNum;
    currentUserIndex = static_cast<int>(accounts.size()) - 1;
    return { true, "Welcome to Nova Private Banking. Your Account Number is " + newAccNum };
}

OperationResult BankingSystem::login(const std::string& identifier, const std::string& password) {
    std::string cleanId = sanitizeInput(identifier);
    if (cleanId.empty() || password.empty()) {
        return { false, "Please enter your Account Number (or Email) and Passcode." };
    }

    std::string lowerId = cleanId;
    std::transform(lowerId.begin(), lowerId.end(), lowerId.begin(), ::tolower);
    std::string hashed = hashPassword(password);

    for (size_t i = 0; i < accounts.size(); ++i) {
        std::string accNumLower = accounts[i].getAccountNumber();
        std::string emailLower = accounts[i].getEmail();
        std::transform(accNumLower.begin(), accNumLower.end(), accNumLower.begin(), ::tolower);
        std::transform(emailLower.begin(), emailLower.end(), emailLower.begin(), ::tolower);

        if (accNumLower == lowerId || emailLower == lowerId) {
            if (accounts[i].getPasswordHash() == hashed) {
                currentUserIndex = static_cast<int>(i);
                return { true, "Authenticated successfully." };
            } else {
                return { false, "Invalid security passcode. Please verify and try again." };
            }
        }
    }

    return { false, "No client account found matching that Account Number or Email." };
}

void BankingSystem::logout() {
    currentUserIndex = -1;
}

bool BankingSystem::isLoggedIn() const {
    return currentUserIndex >= 0 && currentUserIndex < static_cast<int>(accounts.size());
}

const Account* BankingSystem::getCurrentAccount() const {
    if (!isLoggedIn()) return nullptr;
    return &accounts[currentUserIndex];
}

std::vector<Transaction> BankingSystem::getCurrentUserTransactions() const {
    std::vector<Transaction> userTx;
    if (!isLoggedIn()) return userTx;
    std::string accNum = accounts[currentUserIndex].getAccountNumber();
    for (auto it = transactions.rbegin(); it != transactions.rend(); ++it) {
        if (it->getAccountNumber() == accNum) {
            userTx.push_back(*it);
        }
    }
    return userTx;
}

OperationResult BankingSystem::deposit(double amount, const std::string& note) {
    if (!isLoggedIn()) return { false, "Session expired. Please sign in again." };
    if (amount <= 0.0) return { false, "Deposit amount must be greater than $0.00." };
    if (amount > 50000000.0) return { false, "Single deposit exceeds the $50,000,000.00 private limit." };

    std::string cleanNote = sanitizeInput(note);
    if (cleanNote.empty()) cleanNote = "Private Capital Deposit";

    accounts[currentUserIndex].deposit(amount);
    double newBal = accounts[currentUserIndex].getBalance();
    transactions.emplace_back(generateTransactionId(), accounts[currentUserIndex].getAccountNumber(),
                              "DEPOSIT", amount, newBal, "Self Deposit", cleanNote, getCurrentTimestamp());
    saveData();
    return { true, "Deposited " + formatCurrency(amount) + " successfully." };
}

OperationResult BankingSystem::withdraw(double amount, const std::string& note) {
    if (!isLoggedIn()) return { false, "Session expired. Please sign in again." };
    if (amount <= 0.0) return { false, "Withdrawal amount must be greater than $0.00." };
    if (amount > accounts[currentUserIndex].getBalance()) {
        return { false, "Insufficient funds. Available balance is " + formatCurrency(accounts[currentUserIndex].getBalance()) + "." };
    }

    std::string cleanNote = sanitizeInput(note);
    if (cleanNote.empty()) cleanNote = "Private Cash Withdrawal";

    accounts[currentUserIndex].withdraw(amount);
    double newBal = accounts[currentUserIndex].getBalance();
    transactions.emplace_back(generateTransactionId(), accounts[currentUserIndex].getAccountNumber(),
                              "WITHDRAWAL", amount, newBal, "Self Withdrawal", cleanNote, getCurrentTimestamp());
    saveData();
    return { true, "Withdrew " + formatCurrency(amount) + " successfully." };
}

OperationResult BankingSystem::transfer(const std::string& targetAccountNumber, double amount, const std::string& note) {
    if (!isLoggedIn()) return { false, "Session expired. Please sign in again." };
    std::string cleanTarget = sanitizeInput(targetAccountNumber);
    std::transform(cleanTarget.begin(), cleanTarget.end(), cleanTarget.begin(), ::toupper);

    if (cleanTarget.empty()) {
        return { false, "Please enter a recipient Account Number (e.g., NPB-001002)." };
    }
    if (cleanTarget == accounts[currentUserIndex].getAccountNumber()) {
        return { false, "Cannot transfer funds to your own active account." };
    }
    if (amount <= 0.0) {
        return { false, "Transfer amount must be greater than $0.00." };
    }
    if (amount > accounts[currentUserIndex].getBalance()) {
        return { false, "Insufficient funds for wire transfer. Available: " + formatCurrency(accounts[currentUserIndex].getBalance()) };
    }

    int targetIdx = -1;
    for (size_t i = 0; i < accounts.size(); ++i) {
        if (accounts[i].getAccountNumber() == cleanTarget) {
            targetIdx = static_cast<int>(i);
            break;
        }
    }

    if (targetIdx == -1) {
        return { false, "Recipient account '" + cleanTarget + "' was not found." };
    }

    std::string cleanNote = sanitizeInput(note);
    if (cleanNote.empty()) cleanNote = "Private Wire Transfer";

    std::string ts = getCurrentTimestamp();
    accounts[currentUserIndex].withdraw(amount);
    accounts[targetIdx].deposit(amount);

    std::string senderAcc = accounts[currentUserIndex].getAccountNumber();
    std::string receiverAcc = accounts[targetIdx].getAccountNumber();

    transactions.emplace_back(generateTransactionId(), senderAcc, "TRANSFER_OUT",
                              amount, accounts[currentUserIndex].getBalance(),
                              receiverAcc + " (" + accounts[targetIdx].getFullName() + ")",
                              cleanNote, ts);

    transactions.emplace_back(generateTransactionId(), receiverAcc, "TRANSFER_IN",
                              amount, accounts[targetIdx].getBalance(),
                              senderAcc + " (" + accounts[currentUserIndex].getFullName() + ")",
                              cleanNote, ts);

    saveData();
    return { true, "Transferred " + formatCurrency(amount) + " to " + accounts[targetIdx].getFullName() + " (" + receiverAcc + ")." };
}

OperationResult BankingSystem::updateProfile(const std::string& fullName, const std::string& email, const std::string& phone) {
    if (!isLoggedIn()) return { false, "Session expired." };
    std::string cleanName = sanitizeInput(fullName);
    std::string cleanEmail = sanitizeInput(email);
    std::string cleanPhone = sanitizeInput(phone);

    if (!isValidPersonName(cleanName)) return { false, "Full name can only contain letters and spaces (no numbers)." };
    if (cleanEmail.find('@') == std::string::npos || cleanEmail.find('.') == std::string::npos) {
        return { false, "Please provide a valid email address." };
    }
    if (!isValidPhoneNumber(cleanPhone)) return { false, "Phone number can only contain digits (at least 7 digits; no letters)." };

    for (size_t i = 0; i < accounts.size(); ++i) {
        if (static_cast<int>(i) == currentUserIndex) continue;
        std::string existing = accounts[i].getEmail();
        std::string candidate = cleanEmail;
        std::transform(existing.begin(), existing.end(), existing.begin(), ::tolower);
        std::transform(candidate.begin(), candidate.end(), candidate.begin(), ::tolower);
        if (existing == candidate) {
            return { false, "That email address is already registered to another account." };
        }
    }

    accounts[currentUserIndex].setFullName(cleanName);
    accounts[currentUserIndex].setEmail(cleanEmail);
    accounts[currentUserIndex].setPhone(cleanPhone);
    saveData();
    return { true, "Client profile details updated successfully." };
}

std::string BankingSystem::formatCurrency(double amount) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << amount;
    std::string raw = oss.str();
    size_t dotPos = raw.find('.');
    std::string intPart = raw.substr(0, dotPos);
    std::string decPart = raw.substr(dotPos);

    std::string formattedInt;
    int count = 0;
    for (int i = static_cast<int>(intPart.length()) - 1; i >= 0; --i) {
        if (intPart[i] == '-') {
            formattedInt.insert(formattedInt.begin(), '-');
            break;
        }
        if (count > 0 && count % 3 == 0) {
            formattedInt.insert(formattedInt.begin(), ',');
        }
        formattedInt.insert(formattedInt.begin(), intPart[i]);
        count++;
    }
    return "$" + formattedInt + decPart;
}

bool BankingSystem::parseAmount(const std::string& str, double& outAmount) {
    std::string clean;
    for (char c : str) {
        if (c != '$' && c != ',' && c != ' ' && c != '\t') {
            clean.push_back(c);
        }
    }
    if (clean.empty()) return false;
    bool hasDot = false;
    for (size_t i = 0; i < clean.size(); ++i) {
        if (clean[i] == '.') {
            if (hasDot) return false;
            hasDot = true;
        } else if (!std::isdigit(static_cast<unsigned char>(clean[i]))) {
            return false;
        }
    }
    try {
        outAmount = std::stod(clean);
        return outAmount >= 0.0;
    } catch (...) {
        return false;
    }
}
