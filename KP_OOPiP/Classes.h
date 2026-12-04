#pragma once
#include <istream>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

namespace payroll {

    // Ввод закончился: отличает "пора завершить программу" от обычных ошибок
    class InputEnded : public runtime_error {
    public:
        InputEnded() : runtime_error("Ввод завершён") {}
    };

    // Некорректные данные (пустое поле, число вне диапазона и т.п.)
    class ValidationException : public runtime_error {
    public:
        explicit ValidationException(const string& m) : runtime_error("Некорректные данные: " + m) {}
    };

    // Ошибка работы с файлом (нет доступа, повреждённое содержимое, сбой записи)
    class FileException : public runtime_error {
    public:
        explicit FileException(const string& m) : runtime_error(m) {}
    };

    class User {
        string login_;
        unsigned long long hash_;  // хеш пароля, сам пароль не хранится
        int role_;                 // 0 - пользователь, 1 - администратор
    public:
        User(const string& login, unsigned long long hash, int role) : login_(login), hash_(hash), role_(role) {}

        const string& getLogin() const { return login_; }
        unsigned long long getHash() const { return hash_; }
        int getRole() const { return role_; }
        void setHash(unsigned long long hash) { hash_ = hash; }
        void setRole(int role) { role_ = role; }

        friend ostream& operator<<(ostream& os, const User& u);  // логин и роль, хеш не выводится
    };

    // Абстрактный базовый класс всех сотрудников
    class Employee {
        int id_;
        string name_;
        string department_;
        string position_;

        // Общие для всех сотрудников статические поля (определения в func.cpp)
        static int nextId_;
        static double baseRate_;       // базовая ставка налога
        static double highThreshold_;  // порог годового дохода, свыше которого действует доплата
        static double highRate_;       // ставка доплаты с части годового дохода сверх порога

    protected:
        static void checkField(const string& value, const string& what, size_t maxLen) {
            if (value.empty()) throw ValidationException(what + " не может быть пустым");
            if (value.size() > maxLen) throw ValidationException(what + " длиннее " + to_string(maxLen) + " символов");
            if (value.find(';') != string::npos) throw ValidationException(what + ": символ ';' недопустим");  // разделитель в файле
        }
        static void checkRange(double v, const string& what, double hi) {
            if (!(v >= 0.0 && v <= hi))  // !(...) отсекает и NaN
                throw ValidationException("поле «" + what + "» должно быть от 0 до " + to_string(static_cast<long long>(hi)));
        }
        static void checkMoney(double v, const string& what) { checkRange(v, what, 1000000.0); }

    public:
        Employee() : id_(0) {}
        Employee(const string& name, const string& department, const string& position) : id_(0) {
            setName(name);
            setDepartment(department);
            setPosition(position);
        }

        virtual ~Employee() {}

        virtual double gross() const = 0;     // начислено до налога (за месяц)
        virtual string typeName() const = 0;  // название типа для таблицы
        virtual string details() const = 0;   // параметры расчёта текстом

        // Для записи в файл: код типа и поля, свои у каждого типа
        virtual int typeCode() const = 0;
        virtual vector<string> extraFields() const = 0;
        virtual vector<string> extraLabels() const = 0;  // названия этих полей для запроса у пользователя
        virtual void setExtraFields(const vector<string>& f) = 0;  // неверные данные - ValidationException

        double tax() const;  // налог по правилам calcTax
        double net() const;  // к выдаче: начислено минус налог

        int getId() const { return id_; }
        const string& getName() const { return name_; }
        const string& getDepartment() const { return department_; }
        const string& getPosition() const { return position_; }

        void setId(int id) { id_ = id; }
        void setName(const string& n) { checkField(n, "ФИО", 24); name_ = n; }
        void setDepartment(const string& d) { checkField(d, "Отдел", 12); department_ = d; }
        void setPosition(const string& p) { checkField(p, "Должность", 20); position_ = p; }

        enum { MaxId = 1000000000 };  // предел номера: дальше nextId_ переполнил бы int
        static int generateId() {
            if (nextId_ > MaxId) throw ValidationException("закончились свободные номера ID");
            return nextId_++;
        }
        static void syncId(int maxId) { if (maxId >= nextId_) nextId_ = maxId + 1; }  // после чтения из файла

        // Налог с месячного начисления: базовая ставка со всей суммы, плюс доплата
        // с той части годового дохода (начисление * 12), которая превышает порог
        static double calcTax(double monthlyGross);
        static double getBaseRate() { return baseRate_; }
        static double getHighThreshold() { return highThreshold_; }
        static double getHighRate() { return highRate_; }
        static void setBaseRate(double r) {
            if (!(r >= 0.0 && r <= 1.0)) throw ValidationException("ставка налога должна быть от 0 до 100%");
            baseRate_ = r;
        }
    };

    // Запись в формате файла: тип;id;ФИО;отдел;должность;поля типа (без перевода строки)
    ostream& operator<<(ostream& os, const Employee& e);
    // Порядок по ФИО без учёта регистра; равенство - один и тот же ID
    bool operator<(const Employee& a, const Employee& b);
    bool operator==(const Employee& a, const Employee& b);
    // Чтение одной строки того же формата. Неверные данные или другой тип - failbit.
    istream& operator>>(istream& is, Employee& e);

    // Рабочий: оклад + премия + оплата за проекты
    class SalariedEmployee : public Employee {
        double salary_;
        double bonus_;
        int projects_;
    public:
        enum { ProjectPay = 300 };  // оплата за один проект

        SalariedEmployee() : salary_(0), bonus_(0), projects_(0) {}
        SalariedEmployee(const string& name, const string& department, const string& position, double salary, double bonus,
            int projects)
            : Employee(name, department, position), salary_(0), bonus_(0), projects_(0) {
            setSalary(salary);
            setBonus(bonus);
            setProjects(projects);
        }

        double gross() const override { return salary_ + bonus_ + ProjectPay * projects_; }
        string typeName() const override { return "Рабочий"; }
        string details() const override;
        int typeCode() const override { return 1; }  // = EmployeeFactory::Salaried
        vector<string> extraLabels() const override { return { "Оклад", "Премия", "Количество проектов" }; }
        vector<string> extraFields() const override;
        void setExtraFields(const vector<string>& f) override;

        double getSalary() const { return salary_; }
        double getBonus() const { return bonus_; }
        int getProjects() const { return projects_; }
        void setSalary(double s) { checkMoney(s, "Оклад"); salary_ = s; }
        void setBonus(double b) { checkMoney(b, "Премия"); bonus_ = b; }
        void setProjects(int p) { checkRange(p, "Количество проектов", 1000); projects_ = p; }
    };

    // Рабочий по часам: почасовая ставка и часы в неделю
    class HourlyEmployee : public Employee {
        double rate_;   // плата за час
        double hours_;  // часов в неделю
    public:
        HourlyEmployee() : rate_(0), hours_(0) {}
        HourlyEmployee(const string& name, const string& department, const string& position, double rate, double hours)
            : Employee(name, department, position), rate_(0), hours_(0) {
            setRate(rate);
            setHours(hours);
        }

        double gross() const override;  // func.cpp
        string typeName() const override { return "Рабочий по часам"; }
        string details() const override;
        int typeCode() const override { return 2; }  // = EmployeeFactory::HourlyType
        vector<string> extraLabels() const override { return { "Плата за час", "Часов в неделю" }; }
        vector<string> extraFields() const override;
        void setExtraFields(const vector<string>& f) override;

        double getRate() const { return rate_; }
        double getHours() const { return hours_; }
        void setRate(double r) { checkRange(r, "Плата за час", 10000.0); rate_ = r; }
        void setHours(double h) { checkRange(h, "Часов в неделю", 168.0); hours_ = h; }  // в неделе 168 часов
    };

    // Менеджер: как рабочий (оклад, премия, проекты) + надбавка за руководство
    class Manager : public SalariedEmployee {
        double allowance_;
    public:
        Manager() : allowance_(0) {}
        Manager(const string& name, const string& department, const string& position, double salary, double bonus,
            int projects, double allowance)
            : SalariedEmployee(name, department, position, salary, bonus, projects), allowance_(0) {
            setAllowance(allowance);
        }

        double gross() const override { return SalariedEmployee::gross() + allowance_; }
        string typeName() const override { return "Менеджер"; }
        string details() const override;
        int typeCode() const override { return 3; }  // = EmployeeFactory::ManagerType
        vector<string> extraLabels() const override {
            vector<string> r = SalariedEmployee::extraLabels();
            r.push_back("Надбавка");
            return r;
        }
        vector<string> extraFields() const override;
        void setExtraFields(const vector<string>& f) override;

        double getAllowance() const { return allowance_; }
        void setAllowance(double a) { checkMoney(a, "Надбавка"); allowance_ = a; }
    };

    // Фабрика (паттерн "Фабричный метод"): создаёт пустого сотрудника нужного типа,
    // чтобы остальной код не зависел от конкретных классов
    class EmployeeFactory {
    public:
        enum Type { Salaried = 1, HourlyType = 2, ManagerType = 3 };
        enum { TypeCount = 3 };

        static unique_ptr<Employee> create(int type);  // неизвестный тип - ValidationException
        static string typeTitle(int type);             // название типа для меню и файла
    };

    string ToLower(const string& s);  // регистр латиницы и кириллицы 1251 (func.cpp)

    // Сортировка Шелла по произвольному сравнению less(a, b) - "a должен стоять раньше b".
    // Шаблон функции: работает с любым контейнером с произвольным доступом.
    template <typename It, typename Less>
    void shellSort(It first, It last, Less less) {
        long n = last - first;
        for (long gap = n / 2; gap > 0; gap /= 2)
            for (long i = gap; i < n; ++i) {
                auto tmp = *(first + i);
                long j = i;
                while (j >= gap && less(tmp, *(first + j - gap))) {
                    *(first + j) = *(first + j - gap);
                    j -= gap;
                }
                *(first + j) = tmp;
            }
    }

    // Шаблон класса: хранилище объектов. Владеет ими через unique_ptr, поэтому
    // сотрудники разных типов лежат вместе, а delete вызывается автоматически.
    // Результаты sorted/filter/find - копии указателей: записи не дублируются.
    template <typename T>
    class Repository {
        vector<unique_ptr<T>> items_;
    public:
        void add(unique_ptr<T> item) {
            if (!item) throw ValidationException("пустая запись");
            items_.push_back(move(item));
        }
        bool remove(int id) {
            for (size_t i = 0; i < items_.size(); ++i)
                if (items_[i]->getId() == id) {
                    items_.erase(items_.begin() + i);
                    return true;
                }
            return false;
        }
        bool replace(int id, unique_ptr<T> item) {  // подмена записи с тем же ID
            if (!item) throw ValidationException("пустая запись");
            for (size_t i = 0; i < items_.size(); ++i)
                if (items_[i]->getId() == id) {
                    items_[i] = move(item);
                    return true;
                }
            return false;
        }
        void clear() { items_.clear(); }
        size_t size() const { return items_.size(); }
        bool empty() const { return items_.empty(); }

        // Перегрузка: по ID - одна запись или nullptr
        T* find(int id) const {
            for (size_t i = 0; i < items_.size(); ++i)
                if (items_[i]->getId() == id) return items_[i].get();
            return nullptr;
        }
        // По части имени без учёта регистра - все подходящие
        vector<T*> find(const string& part) const {
            vector<T*> r;
            const string p = ToLower(part);
            for (size_t i = 0; i < items_.size(); ++i)
                if (ToLower(items_[i]->getName()).find(p) != string::npos) r.push_back(items_[i].get());
            return r;
        }

        vector<T*> all() const {
            vector<T*> r;
            for (size_t i = 0; i < items_.size(); ++i) r.push_back(items_[i].get());
            return r;
        }
        // Шаблон метода: условие передаётся снаружи (лямбда или функция)
        template <typename Pred>
        vector<T*> filter(Pred pred) const {
            vector<T*> r;
            for (size_t i = 0; i < items_.size(); ++i)
                if (pred(*items_[i])) r.push_back(items_[i].get());
            return r;
        }
        template <typename Less>
        vector<T*> sorted(Less less) const {
            vector<T*> r = all();
            shellSort(r.begin(), r.end(), [&less](T* a, T* b) { return less(*a, *b); });
            return r;
        }
    };

}  // namespace payroll