#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "prop.h"
using namespace std;

namespace payroll {

    // Память под статические поля выделяется здесь, один раз.
    // Порог годового дохода и ставка доплаты - примерные значения, уточнить у преподавателя.
    int Employee::nextId_ = 1;
    double Employee::baseRate_ = 0.13;
    double Employee::highThreshold_ = 350000.1;
    double Employee::highRate_ = 0.12;

    // ---------------- Ввод ----------------

    // Если ввод закончился, бросаем InputEnded: иначе циклы повторного ввода зациклились бы навсегда
    string ReadLine(const string& prompt) {
        cout << prompt;
        string s;
        if (!getline(cin, s)) throw InputEnded();
        return s;
    }

    // ---------------- Вывод ----------------

  
    void PrintMenu(const string& title, const vector<string>& items) {
        cout << string(40, '-') << "\n";
        cout << "| " << left << setw(37) << title << "|\n";
        cout << string(40, '-') << "\n";
        for (size_t i = 0; i < items.size(); ++i) cout << "| " << left << setw(37) << items[i] << "|\n";
        cout << string(40, '-') << "\n";
    }

    string RoleName(int role) { return role == 1 ? "администратор" : "пользователь"; }

    string ToLower(const string& s) {
        string r = s;
        for (size_t i = 0; i < r.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(r[i]);
            if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
            else if (c >= 0xC0 && c <= 0xDF) c = static_cast<unsigned char>(c + 32);
            else if (c == 0xA8) c = 0xB8;
            r[i] = static_cast<char>(c);
        }
        return r;
    }

    string Money(double v) {
        ostringstream os;
        os << fixed << setprecision(2) << v;
        return os.str();
    }

    ostream& operator<<(ostream& os, const User& u) {
        os << left << setw(22) << u.login_ << RoleName(u.role_);
        return os;
    }

    // Сотрудники

    double Employee::calcTax(double monthlyGross) {
        double tax = monthlyGross * baseRate_;
        double annual = monthlyGross * 12;
        if (annual > highThreshold_) tax += (annual - highThreshold_) / 12 * highRate_;
        return Round2(min(tax, monthlyGross));  // налог не может превышать начисление (при ставке 100%)
    }

    double Employee::tax() const { return calcTax(gross()); }
    double Employee::net() const { return Round2(gross() - tax()); }

    // Разбор чисел из файла: всё поле должно быть числом
    static int ParseInt(const string& s, const string& what) {
        try {
            size_t pos = 0;
            int v = stoi(s, &pos);
            if (pos != s.size()) throw invalid_argument("лишние символы");
            return v;
        }
        catch (const logic_error&) {
            throw ValidationException("поле «" + what + "» должно быть целым числом");
        }
    }

    static double ParseMoney(const string& text, const string& what) {
        string s = text;
        replace(s.begin(), s.end(), ',', '.');
        try {
            size_t pos = 0;
            double v = stod(s, &pos);
            if (pos != s.size() || !isfinite(v)) throw invalid_argument("лишние символы");
            return v;
        }
        catch (const logic_error&) {
            throw ValidationException("поле «" + what + "» должно быть числом");
        }
    }

    ostream& operator<<(ostream& os, const Employee& e) {
        os << e.typeCode() << ';' << e.getId() << ';' << e.getName() << ';' << e.getDepartment() << ';' << e.getPosition();
        vector<string> extra = e.extraFields();
        for (size_t i = 0; i < extra.size(); ++i) os << ';' << extra[i];
        return os;
    }

    
    static string SortKey(const string& s) {
        string r = ToLower(s);
        replace(r.begin(), r.end(), static_cast<char>(0xB8), static_cast<char>(0xE5));
        return r;
    }

    bool operator<(const Employee& a, const Employee& b) { return SortKey(a.getName()) < SortKey(b.getName()); }
    bool operator==(const Employee& a, const Employee& b) { return a.getId() == b.getId(); }

    istream& operator>>(istream& is, Employee& e) {
        string line;
        if (!getline(is, line)) return is;

        vector<string> f;
        stringstream ss(line);
        string part;
        while (getline(ss, part, ';')) f.push_back(part);
        if (!line.empty() && line.back() == ';') f.push_back("");  // getline не отдаёт пустое поле в конце

        try {
            if (f.size() < 6) throw ValidationException("слишком мало полей");
            if (ParseInt(f[0], "тип") != e.typeCode()) throw ValidationException("тип записи не совпадает");
            int id = ParseInt(f[1], "ID");
            if (id <= 0 || id > Employee::MaxId) throw ValidationException("ID вне допустимого диапазона");
            e.setName(f[2]);
            e.setDepartment(f[3]);
            e.setPosition(f[4]);
            e.setExtraFields(vector<string>(f.begin() + 5, f.end()));
            e.setId(id);
        }
        catch (const exception&) {
            is.setstate(ios::failbit);  // вызывающий проверяет поток
        }
        return is;
    }

    vector<string> SalariedEmployee::extraFields() const {
        vector<string> r;
        r.push_back(Money(salary_));
        r.push_back(Money(bonus_));
        r.push_back(to_string(projects_));
        return r;
    }

    void SalariedEmployee::setExtraFields(const vector<string>& f) {
        if (f.size() != 3) throw ValidationException("для типа «Рабочий» нужно 3 поля");
        setSalary(ParseMoney(f[0], "Оклад"));
        setBonus(ParseMoney(f[1], "Премия"));
        setProjects(ParseInt(f[2], "Количество проектов"));
    }

    vector<string> HourlyEmployee::extraFields() const {
        vector<string> r;
        r.push_back(Money(rate_));
        r.push_back(Money(hours_));
        return r;
    }

    void HourlyEmployee::setExtraFields(const vector<string>& f) {
        if (f.size() != 2) throw ValidationException("для типа «Рабочий по часам» нужно 2 поля");
        setRate(ParseMoney(f[0], "Плата за час"));
        setHours(ParseMoney(f[1], "Часов в неделю"));
    }

    vector<string> Manager::extraFields() const {
        vector<string> r = SalariedEmployee::extraFields();
        r.push_back(Money(allowance_));
        return r;
    }

    void Manager::setExtraFields(const vector<string>& f) {
        if (f.size() != 4) throw ValidationException("для типа «Менеджер» нужно 4 поля");
        SalariedEmployee::setExtraFields(vector<string>(f.begin(), f.begin() + 3));
        setAllowance(ParseMoney(f[3], "Надбавка"));
    }

    unique_ptr<Employee> ParseEmployee(const string& line) {
        size_t p = line.find(';');
        unique_ptr<Employee> e = EmployeeFactory::create(ParseInt(line.substr(0, p), "тип"));
        istringstream is(line);
        is >> *e;
        if (is.fail()) throw runtime_error("неверная запись сотрудника: " + line);
        return e;
    }

    // Столбцы: ID 4, ФИО 24, Отдел 12, Тип 16, Начислено 11, Налог 10, К выдаче 11 (между ними по 2 пробела)
    void PrintTable(const vector<Employee*>& list, ostream& os) {
        if (list.empty()) {
            os << "Записей нет.\n";
            return;
        }
        os << right << setw(4) << "ID" << "  " << left << setw(24) << "ФИО" << "  " << setw(12) << "Отдел" << "  "
            << setw(16) << "Тип" << "  " << right << setw(11) << "Начислено" << "  " << setw(10) << "Налог" << "  "
            << setw(11) << "К выдаче" << "\n"
            << string(100, '-') << "\n";
        for (size_t i = 0; i < list.size(); ++i) {
            const Employee& e = *list[i];
            os << right << setw(4) << e.getId() << "  " << left << setw(24) << e.getName() << "  " << setw(12)
                << e.getDepartment() << "  " << setw(16) << e.typeName() << "  " << right << setw(11) << Money(e.gross())
                << "  " << setw(10) << Money(e.tax()) << "  " << setw(11) << Money(e.net()) << "\n";
        }
        os << string(100, '-') << "\nВсего записей: " << list.size() << "\n";
    }

    void PrintCard(const Employee& e) {
        cout << "ID:          " << e.getId() << "\n"
            << "ФИО:         " << e.getName() << "\n"
            << "Отдел:       " << e.getDepartment() << "\n"
            << "Должность:   " << e.getPosition() << "\n"
            << "Тип:         " << e.typeName() << " (" << e.details() << ")\n"
            << "Начислено:   " << Money(e.gross()) << "\n"
            << "Налог:       " << Money(e.tax()) << "\n"
            << "К выдаче:    " << Money(e.net()) << "\n";
    }

    static vector<Employee*> SortedById(const Repository<Employee>& staff) {
        return staff.sorted([](const Employee& a, const Employee& b) { return a.getId() < b.getId(); });
    }

    void ShowAll(const Repository<Employee>& staff) { PrintTable(SortedById(staff)); }

    // Ведомость

    static string NowText() {
        time_t t = time(nullptr);
        char buf[32] = "?";
        tm lt;
        if (localtime_s(&lt, &t) == 0) strftime(buf, sizeof buf, "%d.%m.%Y %H:%M", &lt);  // localtime_s - безопасный вариант MSVC
        return buf;
    }

    // Один и тот же текст идёт и на экран, и в файл, поэтому пишем в любой ostream
    static void WriteReport(ostream& os, const Repository<Employee>& staff) {
        os << "ВЕДОМОСТЬ РАСЧЁТА ЗАРПЛАТЫ\n"
            << "Дата: " << NowText() << "\n"
            << "Налог: " << Money(Employee::getBaseRate() * 100) << "% с начисления; при годовом доходе свыше "
            << Money(Employee::getHighThreshold()) << " доплата " << Money(Employee::getHighRate() * 100)
            << "% с превышающей части\n\n";

        vector<Employee*> list = SortedById(staff);
        PrintTable(list, os);
        if (list.empty()) return;

        double gross = 0, tax = 0, net = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            gross += list[i]->gross();
            tax += list[i]->tax();
            net += list[i]->net();
        }
        os << left << setw(62) << "ИТОГО:" << right << "  " << setw(11) << Money(Round2(gross)) << "  " << setw(10)
            << Money(Round2(tax)) << "  " << setw(11) << Money(Round2(net)) << "\n";
    }

    void ReportEmployees(const Repository<Employee>& staff) {
        ostringstream text;
        WriteReport(text, staff);
        cout << text.str();

        ofstream out(REPORT_FILE, ios::trunc);
        out << text.str();
        out.flush();
        if (!out.good()) throw FileException("не удалось записать ведомость в файл «" + REPORT_FILE + "»");
        cout << "\nВедомость сохранена в файл «" << REPORT_FILE << "».\n";
    }

    string SalariedEmployee::details() const {
        return "оклад " + Money(getSalary()) + ", премия " + Money(getBonus()) + ", проектов " + to_string(projects_) +
            " (по " + to_string(static_cast<int>(ProjectPay)) + ")";
    }

    // Месяц = 52 недели / 12
    double HourlyEmployee::gross() const { return Round2(rate_ * hours_ * 52.0 / 12.0); }

    string HourlyEmployee::details() const {
        return "ставка " + Money(rate_) + " за час, " + Money(hours_) + " ч в неделю";
    }

    string Manager::details() const {
        return SalariedEmployee::details() + ", надбавка " + Money(allowance_);
    }

    unique_ptr<Employee> EmployeeFactory::create(int type) {
        switch (type) {
        case Salaried: return unique_ptr<Employee>(new SalariedEmployee());
        case HourlyType: return unique_ptr<Employee>(new HourlyEmployee());
        case ManagerType: return unique_ptr<Employee>(new Manager());
        default: throw ValidationException("неизвестный тип сотрудника: " + to_string(type));
        }
    }

    string EmployeeFactory::typeTitle(int type) { return create(type)->typeName(); }

    // Пункты меню "1. Рабочий", "2. Рабочий по часам", ... по числу типов в фабрике
    static vector<string> TypeItems() {
        vector<string> r;
        for (int t = 1; t <= EmployeeFactory::TypeCount; ++t) r.push_back(to_string(t) + ". " + EmployeeFactory::typeTitle(t));
        return r;
    }

    // Хеширование

   
    unsigned long long HashPassword(const string& password, const string& login) {
        unsigned long long hash = 6180;
        const string data = login + password;
        for (size_t i = 0; i < data.size(); ++i)
            hash = ((hash << 5) + hash) + static_cast<unsigned char>(data[i]);
        return hash;
    }

    // Пользователи

    bool IsValidLogin(const string& login) {
        if (login.empty() || login.size() > 20) return false;
        for (size_t i = 0; i < login.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(login[i]);
            if (!isalnum(c) && c != '_') return false;
        }
        return true;
    }

    bool IsValidPassword(const string& password) { return password.size() >= 4 && password.size() <= 20; }

    int FindUser(const vector<User>& users, const string& login) {
        for (size_t i = 0; i < users.size(); ++i)
            if (users[i].getLogin() == login) return static_cast<int>(i);
        return -1;
    }

    bool RegisterUser(vector<User>& users) {
        string login = ReadLine("Логин (до 20 символов): ");
        if (!IsValidLogin(login)) {
            cout << "Ошибка: логин 1-20 символов, допустимы латинские буквы, цифры и '_'.\n";
            return false;
        }
        if (FindUser(users, login) != -1) {
            cout << "Ошибка: такой логин уже занят.\n";
            return false;
        }

        string password = ReadLine("Пароль (от 4 до 20 символов): ");
        if (!IsValidPassword(password)) {
            cout << "Ошибка: пароль должен быть длиной от 4 до 20 символов.\n";
            return false;
        }

        // Код 112 даёт права администратора
        int code = GetInt<int>("Введите код (если не знаете - введите 0): ", 0, 999999);
        int role = (code == 112) ? 1 : 0;

        users.push_back(User(login, HashPassword(password, login), role));
        cout << "Пользователь создан, роль: " << RoleName(role) << ".\n";
        return true;
    }

    int LoginUser(const vector<User>& users) {
        for (int attempt = 1; attempt <= 3; ++attempt) {
            string login = ReadLine("Логин: ");
            string password = ReadLine("Пароль: ");
            int i = FindUser(users, login);
            // одно и то же сообщение для неверного логина и неверного пароля: нельзя подбирать существующие логины
            if (i != -1 && HashPassword(password, login) == users[i].getHash()) return i;
            cout << "Неверный логин или пароль (попытка " << attempt << " из 3).\n";
        }
        return -1;
    }

    void ChangePassword(vector<User>& users, int current) {
        User& u = users[current];
        if (HashPassword(ReadLine("Текущий пароль: "), u.getLogin()) != u.getHash()) {
            cout << "Неверный текущий пароль.\n";
            return;
        }
        string password = ReadLine("Новый пароль (от 4 до 20 символов): ");
        if (!IsValidPassword(password)) {
            cout << "Ошибка: пароль должен быть длиной от 4 до 20 символов.\n";
            return;
        }
        if (ReadLine("Повторите новый пароль: ") != password) {
            cout << "Пароли не совпадают.\n";
            return;
        }

        const unsigned long long oldHash = u.getHash();
        u.setHash(HashPassword(password, u.getLogin()));
        try {
            SaveUsers(users, USERS_FILE);
        }
        catch (...) {
            u.setHash(oldHash);
            throw;
        }
        cout << "Пароль изменён.\n";
    }

    // Файл пользователей

    // Формат строки: логин;хеш;роль. Нет файла - false (первый запуск).
    // Файл есть, но повреждён - исключение, чтобы следующее сохранение не затёрло данные.
    bool LoadUsers(vector<User>& users, const string& filename) {
        ifstream in(filename);
        if (!in.is_open()) return false;

        vector<User> loaded;
        string line;
        int lineNo = 0;
        while (getline(in, line)) {
            ++lineNo;
            if (line.empty()) continue;
            const string where = filename + ", строка " + to_string(lineNo) + ": ";

            stringstream ss(line);
            string login, hashStr, roleStr, extra;
            if (!getline(ss, login, ';') || !getline(ss, hashStr, ';') || !getline(ss, roleStr, ';') || getline(ss, extra, ';'))
                throw FileException(where + "ожидалось 3 поля (логин;хеш;роль)");
            if (!IsValidLogin(login)) throw FileException(where + "недопустимый логин");
            if (roleStr != "0" && roleStr != "1") throw FileException(where + "роль должна быть 0 или 1");

            unsigned long long hash = 0;
            try {
                size_t pos = 0;
                hash = stoull(hashStr, &pos);
                if (pos != hashStr.size()) throw invalid_argument("лишние символы");
            }
            catch (const logic_error&) {
                throw FileException(where + "неверный хеш");
            }

            if (FindUser(loaded, login) != -1) throw FileException(where + "повторяющийся логин");
            loaded.push_back(User(login, hash, roleStr == "1" ? 1 : 0));
        }
        if (in.bad()) throw FileException("не удалось прочитать файл «" + filename + "»");
        if (loaded.empty()) throw FileException("файл «" + filename + "» не содержит пользователей");

        users = loaded;
        return true;
    }

    void SaveUsers(const vector<User>& users, const string& filename) {
        ofstream out(filename, ios::trunc);
        if (!out.is_open()) throw FileException("не удалось открыть файл «" + filename + "» для записи");
        for (size_t i = 0; i < users.size(); ++i)
            out << users[i].getLogin() << ';' << users[i].getHash() << ';' << users[i].getRole() << '\n';
        out.flush();
        if (!out.good()) throw FileException("ошибка записи в файл «" + filename + "»");
    }

    // Файл работников

    // Читает во временный репозиторий: если файл повреждён, текущие данные не меняются
    bool LoadEmployees(Repository<Employee>& staff, const string& filename) {
        ifstream in(filename);
        if (!in.is_open()) return false;

        string line;
        if (!getline(in, line) || line.compare(0, 5, "rate;") != 0)
            throw FileException(filename + ", строка 1: ожидалась ставка налога (rate;0.13)");
        double rate = 0;
        try {
            size_t pos = 0;
            rate = stod(line.substr(5), &pos);
            if (pos != line.size() - 5) throw invalid_argument("лишние символы");
        }
        catch (const logic_error&) {
            throw FileException(filename + ", строка 1: неверная ставка налога");
        }
        if (!(rate >= 0.0 && rate <= 1.0)) throw FileException(filename + ", строка 1: ставка налога вне диапазона 0..1");

        Repository<Employee> loaded;
        int lineNo = 1, maxId = 0;
        while (getline(in, line)) {
            ++lineNo;
            if (line.empty()) continue;
            const string where = filename + ", строка " + to_string(lineNo) + ": ";
            unique_ptr<Employee> e;
            try {
                e = ParseEmployee(line);
            }
            catch (const exception&) {
                throw FileException(where + "неверная запись сотрудника");
            }
            if (loaded.find(e->getId()) != nullptr) throw FileException(where + "повторяющийся ID " + to_string(e->getId()));
            maxId = max(maxId, e->getId());
            loaded.add(move(e));
        }
        if (in.bad()) throw FileException("не удалось прочитать файл «" + filename + "»");

        staff = move(loaded);
        Employee::setBaseRate(rate);
        Employee::syncId(maxId);
        return true;
    }

    // Пишет во временный файл и только потом подменяет им основной: сбой записи не портит старые данные
    void SaveEmployees(const Repository<Employee>& staff, const string& filename) {
        const string tmp = filename + ".tmp";
        {
            ofstream out(tmp, ios::trunc);
            if (!out.is_open()) throw FileException("не удалось открыть файл «" + tmp + "» для записи");
            out << "rate;" << fixed << setprecision(4) << Employee::getBaseRate() << '\n';
            vector<Employee*> all = staff.all();
            for (size_t i = 0; i < all.size(); ++i) out << *all[i] << '\n';
            out.flush();
            if (!out.good()) throw FileException("ошибка записи в файл «" + tmp + "»");
        }
        remove(filename.c_str());  // в Windows rename не заменяет существующий файл
        if (rename(tmp.c_str(), filename.c_str()) != 0) throw FileException("не удалось сохранить файл «" + filename + "»");
    }

    // Действие над сотрудниками

    void InputEmployee(Employee& e, bool edit) {
        const string hint = edit ? " (Enter - оставить)" : "";
        AskValue("ФИО" + (edit ? " [" + e.getName() + "]" : "") + hint + ": ", edit,
            [&e](const string& s) { e.setName(s); });
        AskValue("Отдел" + (edit ? " [" + e.getDepartment() + "]" : "") + hint + ": ", edit,
            [&e](const string& s) { e.setDepartment(s); });
        AskValue("Должность" + (edit ? " [" + e.getPosition() + "]" : "") + hint + ": ", edit,
            [&e](const string& s) { e.setPosition(s); });

        // Поля типа: названия и значения даёт сам объект, поэтому код не зависит от конкретного класса
        vector<string> labels = e.extraLabels();
        vector<string> values = e.extraFields();
        for (size_t i = 0; i < labels.size(); ++i)
            AskValue(labels[i] + (edit ? " [" + values[i] + "]" : "") + hint + ": ", edit,
                [&e, &values, i](const string& s) {
                    vector<string> t = values;
                    t[i] = s;
                    e.setExtraFields(t);  // при неверном значении бросит исключение, values не изменится
                    values = t;
                });
    }

    // Сбой записи не откатывает изменения в памяти, поэтому говорим об этом прямо
    static void Persist(const Repository<Employee>& staff) {
        try {
            SaveEmployees(staff, EMPLOYEES_FILE);
        }
        catch (const FileException& ex) {
            throw FileException(string(ex.what()) + " (изменения сохранены только до выхода из программы)");
        }
    }

    void AddEmployee(Repository<Employee>& staff) {
        vector<string> items = TypeItems();
        items.push_back("0. Отмена");
        PrintMenu("ТИП СОТРУДНИКА", items);
        int type = GetInt<int>("Выберите тип: ", 0, EmployeeFactory::TypeCount);
        if (type == 0) return;

        unique_ptr<Employee> e = EmployeeFactory::create(type);
        InputEmployee(*e, false);
        e->setId(Employee::generateId());  // ID выдаём в конце, чтобы отменённый ввод не тратил номер
        const int id = e->getId();
        staff.add(move(e));
        cout << "Сотрудник добавлен, ID " << id << ".\n";
        Persist(staff);
    }

    void EditEmployee(Repository<Employee>& staff) {
        int id = GetInt<int>("ID сотрудника: ", 1, Employee::MaxId);
        Employee* found = staff.find(id);
        if (found == nullptr) {
            cout << "Сотрудник с ID " << id << " не найден.\n";
            return;
        }
        PrintCard(*found);
        cout << "\n";

        // Правим копию (сериализация -> разбор): если ввод оборвётся, оригинал не пострадает
        ostringstream os;
        os << *found;
        unique_ptr<Employee> copy = ParseEmployee(os.str());
        InputEmployee(*copy, true);
        staff.replace(id, move(copy));
        cout << "Данные сотрудника обновлены.\n";
        Persist(staff);
    }

    void DeleteEmployee(Repository<Employee>& staff) {
        int id = GetInt<int>("ID сотрудника: ", 1, Employee::MaxId);
        Employee* found = staff.find(id);
        if (found == nullptr) {
            cout << "Сотрудник с ID " << id << " не найден.\n";
            return;
        }
        PrintCard(*found);
        if (GetInt<int>("Удалить? (1 - да, 0 - нет): ", 0, 1) == 0) {
            cout << "Удаление отменено.\n";
            return;
        }
        staff.remove(id);
        cout << "Сотрудник удалён.\n";
        Persist(staff);
    }

    // Поиск, сортировка, фильтрация

    void SearchEmployees(const Repository<Employee>& staff) {
        PrintMenu("ПОИСК", { "1. По ID", "2. По части ФИО", "0. Отмена" });
        int mode = GetInt<int>("Выберите пункт: ", 0, 2);
        if (mode == 1) {
            int id = GetInt<int>("ID сотрудника: ", 1, Employee::MaxId);
            const Employee* e = staff.find(id);
            if (e == nullptr) cout << "Сотрудник с ID " << id << " не найден.\n";
            else PrintCard(*e);
        }
        else if (mode == 2) {
            string part = ReadLine("Часть ФИО: ");
            if (part.empty()) throw ValidationException("строка поиска пуста");
            PrintTable(staff.find(part));
        }
    }

    template <typename T>
    static int Compare(const T& a, const T& b) { return a < b ? -1 : (b < a ? 1 : 0); }

    void SortEmployees(const Repository<Employee>& staff) {
        PrintMenu("СОРТИРОВКА", { "1. По ID", "2. По ФИО", "3. По отделу", "4. По начислению", "5. По сумме к выдаче", "0. Отмена" });
        int field = GetInt<int>("Выберите поле: ", 0, 5);
        if (field == 0) return;
        PrintMenu("ПОРЯДОК", { "1. По возрастанию", "2. По убыванию" });
        bool desc = GetInt<int>("Выберите порядок: ", 1, 2) == 2;

        // Сортировка Шелла нестабильна, поэтому при равных значениях порядок задаёт ID
        auto less = [field, desc](const Employee& a, const Employee& b) {
            int c = 0;
            switch (field) {
            case 1: c = Compare(a.getId(), b.getId()); break;
            case 2: c = Compare(a, b); break;  // operator< по ФИО
            case 3: c = Compare(SortKey(a.getDepartment()), SortKey(b.getDepartment())); break;
            case 4: c = Compare(a.gross(), b.gross()); break;
            default: c = Compare(a.net(), b.net()); break;
            }
            if (c == 0) return a.getId() < b.getId();
            return desc ? c > 0 : c < 0;
            };
        PrintTable(staff.sorted(less));
    }

    void FilterEmployees(const Repository<Employee>& staff) {
        PrintMenu("ФИЛЬТРАЦИЯ", { "1. По типу", "2. По отделу", "3. По диапазону начислений", "0. Отмена" });
        int mode = GetInt<int>("Выберите пункт: ", 0, 3);
        if (mode == 1) {
            PrintMenu("ТИП СОТРУДНИКА", TypeItems());
            int type = GetInt<int>("Выберите тип: ", 1, EmployeeFactory::TypeCount);
            PrintTable(staff.filter([type](const Employee& e) { return e.typeCode() == type; }));
        }
        else if (mode == 2) {
            string dep = ToLower(ReadLine("Отдел: "));
            if (dep.empty()) throw ValidationException("название отдела пусто");
            PrintTable(staff.filter([&dep](const Employee& e) { return ToLower(e.getDepartment()) == dep; }));
        }
        else if (mode == 3) {
            double lo = GetInt<double>("Начислено от: ", 0.0, 100000000.0);
            double hi = GetInt<double>("Начислено до: ", 0.0, 100000000.0);
            if (lo > hi) throw ValidationException("начало диапазона больше конца");
            PrintTable(staff.filter([lo, hi](const Employee& e) { return e.gross() >= lo && e.gross() <= hi; }));
        }
    }

    void TaxRateMenu(const Repository<Employee>& staff) {
        cout << "Базовая ставка налога: " << Money(Employee::getBaseRate() * 100) << "%\n"
            << "Доплата " << Money(Employee::getHighRate() * 100) << "% с части годового дохода свыше "
            << Money(Employee::getHighThreshold()) << "\n";
        double percent = GetInt<double>("Новая базовая ставка в процентах (0 - 100): ", 0.0, 100.0);
        Employee::setBaseRate(Round2(percent) / 100.0);  // 2 знака в процентах = 4 знака в файле
        cout << "Ставка изменена: " << Money(Employee::getBaseRate() * 100) << "%.\n";
        Persist(staff);
    }

    // Управление пользователями (администратор)
    
    // Логин нельзя менять: он входит в хеш пароля как соль
    static void PrintUsers(const vector<User>& users, const string& self) {
        cout << left << setw(4) << "№" << setw(22) << "Логин" << "Роль\n" << string(46, '-') << "\n";
        for (size_t i = 0; i < users.size(); ++i) {
            cout << left << setw(4) << i + 1 << users[i] << (users[i].getLogin() == self ? "  (вы)" : "") << "\n";
        }
        cout << string(46, '-') << "\nВсего пользователей: " << users.size() << "\n";
    }

    // Выбор роли: 1 - пользователь, 2 - администратор
    static int AskRole() {
        PrintMenu("РОЛЬ", { "1. Пользователь", "2. Администратор" });
        return GetInt<int>("Выберите роль: ", 1, 2) - 1;
    }

    static void AddUser(vector<User>& users) {
        string login = ReadLine("Логин (до 20 символов): ");
        if (!IsValidLogin(login)) {
            cout << "Ошибка: логин 1-20 символов, допустимы латинские буквы, цифры и '_'.\n";
            return;
        }
        if (FindUser(users, login) != -1) {
            cout << "Ошибка: такой логин уже занят.\n";
            return;
        }
        string password = ReadLine("Пароль (от 4 до 20 символов): ");
        if (!IsValidPassword(password)) {
            cout << "Ошибка: пароль должен быть длиной от 4 до 20 символов.\n";
            return;
        }
        int role = AskRole();

        users.push_back(User(login, HashPassword(password, login), role));
        try {
            SaveUsers(users, USERS_FILE);
        }
        catch (...) {
            users.pop_back();  // не сохранилось - в памяти не оставляем
            throw;
        }
        cout << "Пользователь добавлен, роль: " << RoleName(role) << ".\n";
    }

    static void EditUser(vector<User>& users, const string& self) {
        string login = ReadLine("Логин пользователя: ");
        int i = FindUser(users, login);
        if (i == -1) {
            cout << "Пользователь не найден.\n";
            return;
        }
        PrintMenu("ИЗМЕНИТЬ", { "1. Пароль", "2. Роль", "0. Отмена" });
        int what = GetInt<int>("Выберите пункт: ", 0, 2);
        if (what == 0) return;

        const User old = users[i];  // для отката, если файл не сохранится
        if (what == 1) {
            string password = ReadLine("Новый пароль (от 4 до 20 символов): ");
            if (!IsValidPassword(password)) {
                cout << "Ошибка: пароль должен быть длиной от 4 до 20 символов.\n";
                return;
            }
            users[i].setHash(HashPassword(password, login));
        }
        else {
            // Свою роль менять нельзя
            if (login == self) {
                cout << "Нельзя менять собственную роль.\n";
                return;
            }
            users[i].setRole(AskRole());
        }
        try {
            SaveUsers(users, USERS_FILE);
        }
        catch (...) {
            users[i] = old;
            throw;
        }
        cout << "Данные пользователя изменены.\n";
    }

    static void DeleteUser(vector<User>& users, const string& self) {
        string login = ReadLine("Логин пользователя: ");
        int i = FindUser(users, login);
        if (i == -1) {
            cout << "Пользователь не найден.\n";
            return;
        }
        if (login == self) {
            cout << "Нельзя удалить самого себя.\n";
            return;
        }
        cout << users[i] << "\n";
        if (GetInt<int>("Удалить? (1 - да, 0 - нет): ", 0, 1) == 0) {
            cout << "Удаление отменено.\n";
            return;
        }

        const User removed = users[i];
        users.erase(users.begin() + i);
        try {
            SaveUsers(users, USERS_FILE);
        }
        catch (...) {
            users.insert(users.begin() + i, removed);
            throw;
        }
        cout << "Пользователь удалён.\n";
    }

    void UsersMenu(vector<User>& users, const string& self) {
        int choice = -1;
        while (choice != 0) {
            PrintMenu("УПРАВЛЕНИЕ ПОЛЬЗОВАТЕЛЯМИ",
                { "1. Список пользователей", "2. Добавить пользователя", "3. Изменить пользователя",
                 "4. Удалить пользователя", "0. Назад" });
            choice = GetInt<int>("Выберите пункт: ", 0, 4);
            cout << "\n";

            try {
                switch (choice) {
                case 1: PrintUsers(users, self); break;
                case 2: AddUser(users); break;
                case 3: EditUser(users, self); break;
                case 4: DeleteUser(users, self); break;
                default: break;
                }
            }
            catch (const InputEnded&) {
                throw;
            }
            catch (const exception& e) {
                cout << "\nОшибка: " << e.what() << "\n";
            }
        }
    }

    
    void AdminMenu(vector<User>& users, string self, Repository<Employee>& staff) {
        int choice = -1;
        while (choice != 0) {
            PrintMenu("МЕНЮ АДМИНИСТРАТОРА",
                { "1. Просмотр сотрудников", "2. Добавить сотрудника", "3. Редактировать сотрудника",
                 "4. Удалить сотрудника", "5. Поиск", "6. Сортировка", "7. Фильтрация",
                 "8. Ведомость (отчёт)", "9. Ставка налога", "10. Пользователи", "0. Разлогиниться" });
            choice = GetInt<int>("Выберите пункт: ", 0, 10);
            cout << "\n";

            try {
                switch (choice) {
                case 1:
                    ShowAll(staff);
                    break;
                case 2:
                    AddEmployee(staff);
                    break;
                case 3:
                    ShowAll(staff);
                    EditEmployee(staff);
                    break;
                case 4:
                    ShowAll(staff);
                    DeleteEmployee(staff);
                    break;
                case 5:
                    SearchEmployees(staff);
                    break;
                case 6:
                    SortEmployees(staff);
                    break;
                case 7:
                    FilterEmployees(staff);
                    break;
                case 8:
                    ReportEmployees(staff);
                    break;
                case 9:
                    TaxRateMenu(staff);
                    break;
                case 10:
                    UsersMenu(users, self);
                    break;
                default:
                    break;
                }
            }
            catch (const InputEnded&) {
                throw;
            }
            catch (const exception& e) {
                cout << "\nОшибка: " << e.what() << "\n";
            }
        }
    }

   
    void UserMenu(vector<User>& users, int current, Repository<Employee>& staff) {
        int choice = -1;
        while (choice != 0) {
            PrintMenu("МЕНЮ ПОЛЬЗОВАТЕЛЕЙ",
                { "1. Просмотр сотрудников", "2. Поиск", "3. Сортировка", "4. Фильтрация",
                 "5. Ведомость (отчёт)", "6. Сменить пароль", "0. Разлогиниться" });
            choice = GetInt<int>("Выберите пункт: ", 0, 6);
            cout << "\n";

            try {
                switch (choice) {
                case 1:
                    ShowAll(staff);
                    break;
                case 2:
                    SearchEmployees(staff);
                    break;
                case 3:
                    SortEmployees(staff);
                    break;
                case 4:
                    FilterEmployees(staff);
                    break;
                case 5:
                    ReportEmployees(staff);
                    break;
                case 6:
                    ChangePassword(users, current);
                    break;
                default:
                    break;
                }
            }
            catch (const InputEnded&) {
                throw;
            }
            catch (const exception& e) {
                cout << "\nОшибка: " << e.what() << "\n";
            }
        }
    }

}  // namespace payroll