#include <iostream>
#include <cstdlib>
#include <memory>
#include <string>
#include <limits>
#include <cmath>
#include <clocale>
#include <exception>
#include <cctype>
#include <algorithm>
#include "models.hpp"
#include "pid_controller.hpp"
#include "simulation.hpp"

using namespace std;

// ============================================================
// ВАЛИДАЦИЯ ИМЕНИ ФАЙЛА (защита от Command / Path Injection)
// ============================================================
static bool isValidFileName(const string& filename)
{
    if (filename.empty()) {
        return false;
    }
    if (filename.find("..") != string::npos) {
        return false;
    }
    for (char c : filename) {
        if (!std::isalnum(static_cast<unsigned char>(c)) &&
            c != '.' && c != '_' && c != '-') {
            return false;
        }
    }
    return true;
}

// ============================================================
// САНITIZАЦИЯ СТРОК ДЛЯ ЛОГИРОВАНИЯ (защита от Logging Injection)
// Удаляет переносы строк и другие управляющие символы,
// чтобы злоумышленник не мог "подделать" лог.
// ============================================================
static string sanitizeForLog(const string& input)
{
    string output;
    output.reserve(input.size());
    for (char c : input) {
        if (c == '\n' || c == '\r' || c == '\t' ||
            static_cast<unsigned char>(c) < 32) {
            output += ' ';  // Заменяем управляющие символы пробелом
        }
        else {
            output += c;
        }
    }
    return output;
}

// ============================================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ВВОДА
// ============================================================
double readDouble(const string& message)
{
    double value;
    while (true) {
        cout << message;
        cin >> value;
        if (cin && isfinite(value)) {
            return value;
        }
        cout << "Ошибка! Введите корректное конечное число.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

int readInt(const string& message)
{
    int value;
    while (true) {
        cout << message;
        cin >> value;
        if (cin) {
            return value;
        }
        cout << "Ошибка! Введите целое число.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

// ============================================================
// ГЛАВНАЯ ФУНКЦИЯ
// ============================================================
int main()
{
    setlocale(LC_ALL, "");
    try {
        cout << "====================================\n";
        cout << "    PID CONTROL SYSTEM - TASK 3\n";
        cout << "====================================\n";

        // 1. Выбор математической модели
        cout << "\n====================================\n";
        cout << "       MODEL SELECTION\n";
        cout << "====================================\n";
        cout << "1. Model 1.10 - Linear model with delay\n";
        cout << "2. Model 2.4  - Nonlinear model\n";
        cout << "3. Model 3.8  - Differential equation\n";

        int modelChoice = readInt("Choose model (1-3): ");
        while (modelChoice < 1 || modelChoice > 3) {
            cout << "Invalid choice. Select 1, 2 or 3.\n";
            modelChoice = readInt("Choose model (1-3): ");
        }

        unique_ptr<Model> model = nullptr;
        if (modelChoice == 1) {
            cout << "\nParameters of Model 1.10:\n";
            double a1 = readDouble("Enter a1: ");
            double b1 = readDouble("Enter b1: ");
            double b2 = readDouble("Enter b2: ");
            model = make_unique<Model1_10>(a1, b1, b2);
        }
        else if (modelChoice == 2) {
            cout << "\nParameters of Model 2.4:\n";
            double a = readDouble("Enter a: ");
            double b = readDouble("Enter b: ");
            model = make_unique<Model2_4>(a, b);
        }
        else if (modelChoice == 3) {
            cout << "\nParameters of Model 3.8:\n";
            double a1 = readDouble("Enter a1: ");
            double a2 = readDouble("Enter a2: ");
            double b = readDouble("Enter b: ");
            model = make_unique<Model3_8>(a1, a2, b);
        }
        cout << "\nSelected model: " << model->getName() << "\n";

        // 2. Настройка PID-регулятора
        cout << "\n====================================\n";
        cout << "       PID CONFIGURATION\n";
        cout << "====================================\n";
        double kp = readDouble("Enter Kp: ");
        double ki = readDouble("Enter Ki: ");
        double kd = readDouble("Enter Kd: ");
        cout << "\nControl signal limits:\n";
        double minOutput = readDouble("Enter minimum output: ");
        double maxOutput = readDouble("Enter maximum output: ");

        PIDController pid(kp, ki, kd, minOutput, maxOutput);

        // 3. Настройка параметров моделирования
        cout << "\n====================================\n";
        cout << "      SIMULATION CONFIGURATION\n";
        cout << "====================================\n";
        cout << "1. Fixed number of steps (Mode A)\n";
        cout << "2. Until required accuracy (Mode B)\n";

        int modeChoice = readInt("Choose simulation mode (1-2): ");
        while (modeChoice != 1 && modeChoice != 2) {
            cout << "Invalid choice. Select 1 or 2.\n";
            modeChoice = readInt("Choose simulation mode (1-2): ");
        }

        SimulationConfig config;
        if (modeChoice == 1) {
            config.mode = SimulationMode::FixedSteps;
            config.steps = readInt("Enter number of simulation steps: ");
        }
        else {
            config.mode = SimulationMode::UntilSettled;
            config.epsilon = readDouble("Enter required accuracy epsilon: ");
            config.maxSteps = readInt("Enter maximum number of steps: ");
        }

        cout << "\nInitial conditions:\n";
        config.setpoint = readDouble("Enter setpoint: ");
        config.initialY = readDouble("Enter initial output value: ");
        config.dt = readDouble("Enter time step dt: ");

        // 4. Запуск моделирования
        cout << "\nStarting simulation...\n";
        SimulationResult result = runSimulation(*model, pid, config);

        // 5. Вывод результатов
        printSimulationResults(result);

        // 6. Сохранение в CSV
        cout << "\nEnter CSV file name (e.g., result.csv): ";
        string fileName;
        cin >> fileName;

        // ✅ ЗАЩИТА ОТ INJECTION: валидация имени файла
        if (!isValidFileName(fileName)) {
            cerr << "\n[ERROR] Invalid file name. "
                << "Use only letters, numbers, dots, underscores, and hyphens.\n";
            return 1;
        }

        if (exportSimulationCSV(result, fileName)) {
            // ✅ ЗАЩИТА ОТ LOGGING INJECTION: санитизация перед выводом
            const string safeFileName = sanitizeForLog(fileName);
            cout << "[OK] Results successfully saved to "
                << safeFileName << "\n";

            // Формируем команду (fileName уже проверен isValidFileName)
            const string plotCommand = "python plot_results.py \"" + safeFileName + "\"";
            cout << "[INFO] Generating plot automatically...\n";

            // ✅ ЗАЩИТА ОТ COMMAND INJECTION:
            // fileName прошёл isValidFileName → содержит только [a-zA-Z0-9._-]
            // Это гарантирует, что в system() не попадут ; | & $ ` и т.д.
            int ret = std::system(plotCommand.c_str());
            if (ret != 0) {
                cout << "[WARNING] Failed to run Python plot script.\n";
                cout << "Make sure Python is installed and added to PATH, "
                    << "and 'matplotlib' is installed.\n";
                // ✅ ЗАЩИТА ОТ LOGGING INJECTION
                const string safeCommand = sanitizeForLog(plotCommand);
                cout << "You can still plot it manually later by running: "
                    << safeCommand << "\n";
            }
        }
        else {
            cout << "[ERROR] Could not create CSV file.\n";
        }

        cout << "\nSimulation completed successfully.\n";
    }
    catch (const exception& e) {
        cerr << "\nPROGRAM ERROR: " << e.what() << "\n";
        return 1;
    }
    return 0;
}