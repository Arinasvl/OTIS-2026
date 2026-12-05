#include "simulation.hpp"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <stdexcept>
#include <string>
#include <filesystem>

using namespace std;

// ============================================================
// ПРОВЕРКА ПАРАМЕТРОВ
// ============================================================
static void validateConfig(const SimulationConfig& config)
{
    if (config.dt <= 0.0) {
        throw invalid_argument("Time step must be greater than zero");
    }
    if (!isfinite(config.dt) || !isfinite(config.setpoint) ||
        !isfinite(config.initialY) || !isfinite(config.epsilon)) {
        throw invalid_argument("Simulation parameters must be finite");
    }
    if (config.mode == SimulationMode::FixedSteps && config.steps <= 0) {
        throw invalid_argument("Number of steps must be greater than zero");
    }
    if (config.mode == SimulationMode::UntilSettled) {
        if (config.epsilon <= 0.0) {
            throw invalid_argument("Epsilon must be greater than zero");
        }
        if (config.maxSteps <= 0) {
            throw invalid_argument("Maximum number of steps must be greater than zero");
        }
    }
}

// ============================================================
// ЗАПУСК МОДЕЛИРОВАНИЯ
// ============================================================
SimulationResult runSimulation(
    Model& model,
    PIDController& pid,
    const SimulationConfig& config
)
{
    validateConfig(config);
    SimulationResult result;
    result.mode = config.mode;

    model.reset();
    pid.reset();

    double y = config.initialY;
    double initialError = config.setpoint - y;

    result.rows.push_back({
        0,
        0.0,
        config.setpoint,
        y,
        initialError,
        0.0
        });

    if (config.mode == SimulationMode::UntilSettled &&
        fabs(initialError) <= config.epsilon) {
        result.settled = true;
        return result;
    }

    int totalSteps = (config.mode == SimulationMode::FixedSteps)
        ? config.steps
        : config.maxSteps;

    for (int i = 1; i <= totalSteps; i++) {
        double error = config.setpoint - y;
        double u = pid.calculate(error, config.dt);
        double nextY = model.calculateNext(y, u, config.dt);

        if (!isfinite(nextY)) {
            throw runtime_error("The mathematical model returned a non-finite value");
        }

        y = nextY;
        double nextError = config.setpoint - y;
        double currentTime = i * config.dt;

        result.rows.push_back({
            i,
            currentTime,
            config.setpoint,
            y,
            nextError,
            u
            });
        result.stepsPerformed = i;

        if (config.mode == SimulationMode::UntilSettled &&
            fabs(nextError) <= config.epsilon) {
            result.settled = true;
            break;
        }
    }
    return result;
}

// ============================================================
// ВЫВОД РЕЗУЛЬТАТОВ
// ============================================================
void printSimulationResults(const SimulationResult& result)
{
    cout << fixed << setprecision(4);
    cout << "\n";
    cout << "============================================================\n";
    cout << "                 SIMULATION RESULTS\n";
    cout << "============================================================\n";
    cout << left
        << setw(8) << "Step "
        << setw(12) << "Time "
        << setw(14) << "Setpoint "
        << setw(14) << "Output "
        << setw(14) << "Error "
        << setw(14) << "Control "
        << "\n";
    cout << "------------------------------------------------------------\n";

    for (const SimulationRow& row : result.rows) {
        cout << left
            << setw(8) << row.step
            << setw(12) << row.time
            << setw(14) << row.setpoint
            << setw(14) << row.y
            << setw(14) << row.error
            << setw(14) << row.u
            << "\n";
    }

    cout << "------------------------------------------------------------\n";
    cout << "Steps performed: " << result.stepsPerformed << "\n";

    if (result.mode == SimulationMode::FixedSteps) {
        cout << "Status: Fixed-step simulation completed\n";
    }
    else if (result.settled) {
        cout << "Status: Settled regime reached\n";
    }
    else {
        cout << "Status: Maximum number of steps reached\n";
    }
    cout << "============================================================\n";
}

// ============================================================
// ЭКСПОРТ В CSV (с защитой от Path Injection через std::filesystem)
// ============================================================
bool exportSimulationCSV(
    const SimulationResult& result,
    const string& fileName
)
{
    // ✅ ЗАЩИТА ОТ PATH INJECTION: используем std::filesystem
    filesystem::path filePath(fileName);

    // Нормализуем путь (убираем .., ., лишние слеши)
    filesystem::path normalizedPath = filePath.lexically_normal();

    // Проверяем, что путь не выходит за пределы текущей директории
    if (normalizedPath.is_absolute() ||
        normalizedPath.string().find("..") != string::npos) {
        throw invalid_argument(
            "Invalid file name: absolute paths and parent directory references are not allowed"
        );
    }

    // Проверяем, что имя файла содержит только безопасные символы
    string filename = normalizedPath.filename().string();
    for (char c : filename) {
        if (!isalnum(static_cast<unsigned char>(c)) &&
            c != '.' && c != '_' && c != '-') {
            throw invalid_argument(
                "Invalid file name: contains forbidden characters"
            );
        }
    }

    ofstream file(normalizedPath);
    if (!file.is_open()) {
        return false;
    }

    file << "Step,Time,Setpoint,Output,Error,Control\n";
    file << fixed << setprecision(6);

    for (const SimulationRow& row : result.rows) {
        file << row.step << ","
            << row.time << ","
            << row.setpoint << ","
            << row.y << ","
            << row.error << ","
            << row.u << "\n";
    }

    file.close();
    return true;
}