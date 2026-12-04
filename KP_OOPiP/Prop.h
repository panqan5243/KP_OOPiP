#pragma once
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include "classes.h"
using namespace std;

namespace payroll {

    const string USERS_FILE = "users.txt";
    const string EMPLOYEES_FILE = "employees.txt";
    const string REPORT_FILE = "report.txt";

    // Ввод
    string ReadLine(const string& prompt);

    // Ввод числа любого типа (int, double, ...) в диапазоне [lo, hi]; повторяет запрос до верного ввода.
    // Шаблон должен лежать в заголовке: компилятор создаёт нужный вариант в месте вызова.
    template <typename T>
    T GetInt(const string& prompt, T lo = numeric_limits<T>::lowest(), T hi = numeric_limits<T>::max()) {
        while (true) {
            string s = ReadLine(prompt);
            replace(s.begin(), s.end(), ',', '.');  // 7,5 -> 7.5
            istringstream iss(s);
            T v = T();
            if ((iss >> v) && iss.peek() == char_traits<char>::eof() && v >= lo && v <= hi) return v;  // eof: после числа нет лишних символов
            if (lo == numeric_limits<T>::lowest() && hi == numeric_limits<T>::max()) {
                cout << "Ошибка. Введите число.\n";
            }
            else {
                ostringstream range;  // fixed: чтобы 1000000.0 не печаталось как 1e+06
                range << fixed << setprecision(2) << lo << " до " << hi;
                cout << "Ошибка. Введите число от " << range.str() << ".\n";
            }
        }
    }

    // Запрос значения с повторением, пока apply (обычно сеттер) не примет его без ValidationException.
    // canKeep: пустая строка оставляет прежнее значение (при редактировании).
    template <typename F>
    void AskValue(const string& prompt, bool canKeep, F apply) {
        while (true) {
            string s = ReadLine(prompt);
            size_t b = s.find_first_not_of(" \t\r");
            s = (b == string::npos) ? "" : s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
            if (s.empty() && canKeep) return;
            try {
                apply(s);
                return;
            }
            catch (const ValidationException& e) {
                cout << e.what() << "\n";
            }
        }
    }

    // Вывод
    void PrintMenu(const string& title, const vector<string>& items);
    string RoleName(int role);
    string Money(double v);
    inline double Round2(double v) { return round(v * 100.0) / 100.0; }  // округление до копеек
    void PrintTable(const vector<Employee*>& list, ostream& os = cout);  // таблица или "Записей нет."
    void PrintCard(const Employee& e);               // подробная карточка
    void ShowAll(const Repository<Employee>& staff); // все записи по возрастанию ID

    // Сотрудники в строках файла
    unique_ptr<Employee> ParseEmployee(const string& line);  // тип определяется по первому полю

    // Действия над сотрудниками (с сохранением в файл)
    void InputEmployee(Employee& e, bool edit);  // edit: пустой ввод оставляет прежнее значение
    void AddEmployee(Repository<Employee>& staff);
    void EditEmployee(Repository<Employee>& staff);
    void DeleteEmployee(Repository<Employee>& staff);
    void ReportEmployees(const Repository<Employee>& staff);  // ведомость на экран и в report.txt
    void TaxRateMenu(const Repository<Employee>& staff);       // показать правила налога и сменить базовую ставку

    // Поиск, сортировка, фильтрация (только чтение)
    void SearchEmployees(const Repository<Employee>& staff);
    void SortEmployees(const Repository<Employee>& staff);
    void FilterEmployees(const Repository<Employee>& staff);

    // Файл сотрудников: первая строка rate;<ставка налога>, далее по строке на сотрудника
    bool LoadEmployees(Repository<Employee>& staff, const string& filename);  // false, если файла ещё нет
    void SaveEmployees(const Repository<Employee>& staff, const string& filename);

    // Хеширование
    unsigned long long HashPassword(const string& password, const string& login);

    // Пользователи
    bool IsValidLogin(const string& login);
    bool IsValidPassword(const string& password);                  // 4-20 символов
    int FindUser(const vector<User>& users, const string& login);  // индекс или -1
    bool RegisterUser(vector<User>& users);                        // true, если пользователь создан
    int LoginUser(const vector<User>& users);                      // индекс или -1
    void ChangePassword(vector<User>& users, int current);         // смена пароля текущего пользователя

    // Файл пользователей
    bool LoadUsers(vector<User>& users, const string& filename);   // false, если файла ещё нет
    void SaveUsers(const vector<User>& users, const string& filename);

    // Меню после входа
    void AdminMenu(vector<User>& users, string self, Repository<Employee>& staff);  // self - логин вошедшего
    void UsersMenu(vector<User>& users, const string& self);  // управление пользователями (только администратор)
    void UserMenu(vector<User>& users, int current, Repository<Employee>& staff);

}  // namespace payroll