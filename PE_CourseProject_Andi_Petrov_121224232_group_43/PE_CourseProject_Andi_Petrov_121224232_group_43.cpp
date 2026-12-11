#include <iostream>
#include <string>
#include <stdexcept>
#include <map>
#include <vector>
#include <regex>
#include <algorithm>
#include <numeric>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <iterator>
#include <Windows.h> // Използвам го за задаване на UTF8 стандарт на конзолата, за да може да се изобразява текста на кирилица. Няма да работи на Linux.

const double waterPrice = 2.11; //Цена в € на м^3 вода. Източник: Софийска вода
const double electricityPrice = 0.09297; //Цена на €/кВтч. Източник: Електрохолд

struct Period 
	//Структура, която представлява период от време, за който се издава фактура. Както е по условие, период(месец/година).
{
private:
	int startYear;
	int startMonth;
	int endYear;
	int endMonth;

	static int validateYear(int year) {
		if (year <= 0) {
			throw std::invalid_argument("Невалиден вход. Годината не може да бъде 0 или отрицателно число.");
		}
		return year;
	}

	static int validateMonth(int month) {
		if (month < 1 || month > 12) {
			throw std::invalid_argument("Невалиден вход. Месецът трябва да бъде между 1 и 12.");
		}
		return month;
	}

public:
	int getStartYear() const { return startYear; }
	int getStartMonth() const { return startMonth; }
	int getEndYear() const { return endYear; }
	int getEndMonth() const { return endMonth; }

	Period(int startYear, int startMonth, int endYear, int endMonth) : startYear(validateYear(startYear)), startMonth(validateMonth(startMonth)), endYear(validateYear(endYear)), endMonth(validateMonth(endMonth))
	{
		if (startYear > endYear || (startYear == endYear && startMonth > endMonth)) {
			throw std::invalid_argument("Невалиден вход. Началната дата не може да бъде след крайната дата.");
		}
	}

	Period() : Period(1, 1, 1, 1) {}

	int getPeriodInMonths() const {
		return (endYear - startYear) * 12 + (endMonth - startMonth) + 1; // +1, защото периодът включва и началния месец, и крайния месец.
	}

	bool overlaps(const Period& other) const { //Проверява дали два периода се застъпват.
		return(startYear * 12 + startMonth) <= (other.endYear * 12 + other.endMonth) &&
			(other.startYear * 12 + other.startMonth) <= (endYear * 12 + endMonth);
	}

	bool contains(const Period& other) const { //Проверява дали един период съдържа друг.
		return (startYear * 12 + startMonth) <= (other.startYear * 12 + other.startMonth) &&
			(endYear * 12 + endMonth) >= (other.endYear * 12 + other.endMonth);
	}

	friend std::ostream& operator<<(std::ostream& os, const Period& period) { // Служи за лесно извеждане на периодите.

		os << period.startMonth << "." << period.startYear << " - " << period.endMonth << "." << period.endYear;
		return os;
	}

};

enum class SectorType
{
	FruitsVegetables, Dairy, Meat, Handmade
};

static std::string toString(SectorType sector) {
	switch (sector) {
	case SectorType::FruitsVegetables:
		return "Плодове и зеленчуци";
	case SectorType::Dairy:
		return "Млечни продукти";
	case SectorType::Meat:
		return "Месо";
	case SectorType::Handmade:
		return "Ръчно изработени изделия";
	}
	throw std::out_of_range("Невалиден вход. Не съществува такъв сектор.");
}

enum class StatusType
{
	Available, Occupied, UnderMaintenance
};

static std::string toString(StatusType status) {
	switch (status) {
	case StatusType::Available:
		return "Свободен";
	case StatusType::Occupied:
		return "Зает";
	case StatusType::UnderMaintenance:
		return "В ремонт";
	}
	throw std::out_of_range("Невалиден вход. Не съществува такъв статус.");
}

class Tenant
{

private:
	std::string EIK_EGN = "";
	std::string name = "";
	std::string phone = "";
	int certificateNumber = 1;
	Period contractPeriod;

	static std::string validateEIK_EGN(const std::string& newEGN) {
		if (newEGN.length() < 9 || newEGN.length() > 10) {
			throw std::invalid_argument("Невалиден вход. ЕГН или ЕИК трябва да бъде между 9 и 10 цифри.");
		}
		if (newEGN.find_first_not_of("0123456789") != std::string::npos) {
			throw std::invalid_argument("Невалиден вход. ЕГН или ЕИК трябва да съдържа само цифри.");
		}
		return newEGN;
	}

	static std::string validateName(const std::string& newName) {
		//Не извършвам валидация на името, освен да проверя дали е празно, по-кратко от 2 символа или по-дълго от 70. 
		//Също забранявам ";", защото се използва като разделител във файловете.
		//Водя се по тази статия: https://www.kalzumeus.com/2010/06/17/falsehoods-programmers-believe-about-names/
		if (newName.empty()) {
			throw std::invalid_argument("Невалиден вход. Името не може да бъде празно.");
		}
		if (newName.length() < 2) {
			throw std::invalid_argument("Невалиден вход. Името не може да бъде по-кратко от 2 символа.");
		}
		if (newName.length() > 70) {
			throw std::invalid_argument("Невалиден вход. Името не може да бъде повече от 70 символа.");
		}
		if (newName.find(';') != std::string::npos) {
			throw std::invalid_argument("Невалиден вход. Името не може да съдържа символа ';'.");
		}
		return newName;
	}

	static std::string validatePhone(const std::string& newPhone) {
		//Проверявам дали телефонният номер е валиден. Може да съдържа само цифри и, ако е необходимо, '+' на първа позиция. Трябва да е между 9 и 15 цифри.
		static const std::regex phonePattern(R"(^\+?[0-9]{9,15}$)");

		if (!std::regex_match(newPhone, phonePattern))
		{
			throw std::invalid_argument("Невалиден вход. Телефонният номер трябва да е във формат 'XXXX...' или '+XXXX...' с дължина между 9 и 15 цифри.");
		}

		return newPhone;
	}

	static int validateCertificateNumber(int newCertificateNumber) {
		if (newCertificateNumber <= 0) {
			throw std::invalid_argument("Невалиден вход. Номерът на сертификата не може да бъде отрицателно число или 0.");
		}
		return newCertificateNumber;
	}

public:


	std::string getEGN() const { return EIK_EGN; }
	std::string getName() const { return name; }
	std::string getPhone() const { return phone; }
	int getCertificateNumber() const { return certificateNumber; }
	Period getContractPeriod() const { return contractPeriod; }

	void setEGN(const std::string& newEGN) { EIK_EGN = validateEIK_EGN(newEGN); }

	void setName(const std::string& newName) { name = validateName(newName); }

	void setPhone(const std::string& newPhone) { phone = validatePhone(newPhone); }

	void setCertificateNumber(int newCertificateNumber) { certificateNumber = validateCertificateNumber(newCertificateNumber); }

	void setContractPeriod(const Period& newContractPeriod) { contractPeriod = newContractPeriod; }

	Tenant() = default;

	Tenant(const std::string& egn, const std::string& tenantName, const std::string& phoneNumber,
		int certificate, const Period& contract)
		: EIK_EGN(validateEIK_EGN(egn)), name(validateName(tenantName)), phone(validatePhone(phoneNumber)),
		certificateNumber(validateCertificateNumber(certificate)), contractPeriod(contract) {
	}

	Tenant(const std::string& egn, const std::string& tenantName, const std::string& phoneNumber, int certificate)
		: Tenant(egn, tenantName, phoneNumber, certificate, Period()) {
	}

	friend std::ostream& operator<<(std::ostream& os, const Tenant& tenant) {
		os << "Име: " << tenant.getName() << std::endl;
		os << "ЕГН/ЕИК: " << tenant.getEGN() << std::endl;
		os << "Телефон: " << tenant.getPhone() << std::endl;
		os << "Номер на сертификат: " << tenant.getCertificateNumber() << std::endl;
		os << "Период на договора: " << tenant.getContractPeriod() << std::endl;
		return os;
	}
};

class MarketStall
{

private:
	int id = 1;
	SectorType sector = SectorType::FruitsVegetables;
	double area = 1;
	double rentPerSquareMeter = 0;
	StatusType status = StatusType::Available;
	Tenant* tenant = nullptr;

	static int validateId(int newId) {
		if (newId < 0) {
			throw std::invalid_argument("Невалиден вход. Идентификационният номер не може да бъде отрицателно число.");
		}
		return newId;
	}

	static SectorType validateSector(SectorType newSector) {

		switch (newSector) {
		case SectorType::FruitsVegetables:
			return newSector;
		case SectorType::Dairy:
			return newSector;
		case SectorType::Meat:
			return newSector;
		case SectorType::Handmade:
			return newSector;
		}
		throw std::out_of_range("Невалиден вход. Не съществува такъв сектор.");
	}

	static double validateArea(double newArea) {
		if (newArea <= 0) {
			throw std::invalid_argument("Невалиден вход. Площта не може да бъде отрицателно число или 0.");
		}
		return newArea;
	}

	static double validateRentPerSquareMeter(double newRent) {
		if (newRent < 0) {
			throw std::invalid_argument("Невалиден вход. Наемът на квадратен метър не може да бъде отрицателно число.");
		}
		return newRent;
	}

	static StatusType validateStatus(StatusType newStatus) {

		switch (newStatus) {
		case StatusType::Available:
			return newStatus;
		case StatusType::Occupied:
			return newStatus;
		case StatusType::UnderMaintenance:
			return newStatus;
		}
		throw std::out_of_range("Невалиден вход. Не съществува такъв статус.");
	}

public:

	int getId() const { return id; }
	SectorType getSector() const { return sector; }
	double getArea() const { return area; }
	double getRentPerSquareMeter() const { return rentPerSquareMeter; }
	StatusType getStatus() const { return status; }
	Tenant* getTenant() const { return tenant; }

	void setId(int newId) 
	{
		id = validateId(newId);
	}

	void setSector(SectorType newSector) 
	{
		sector = validateSector(newSector); 
	}
	
	void setArea(double newArea) 
	{
		area = validateArea(newArea);
	}

	void setRentPerSquareMeter(double newRent) {
		rentPerSquareMeter = validateRentPerSquareMeter(newRent);
	}

	void setStatus(StatusType newStatus) 
	{
		validateStatus(newStatus);
		if (newStatus == StatusType::Occupied && tenant == nullptr)
		{
			throw std::invalid_argument("Щандът не може да бъде зает без наемател.");
		}
		if (newStatus != StatusType::Occupied && tenant != nullptr)
		{
			throw std::invalid_argument("Щандът не може да бъде свободен или в ремонт, когато има наемател");
		}
		status = newStatus;
	}

	void assignTenant(Tenant* newTenant)
	{
		if (newTenant == nullptr)
		{
			throw std::invalid_argument("Невалидна стойност за наемател.");
		}
		if (status != StatusType::Available)
		{
			throw std::invalid_argument("Щандът не е свободен.");
		}
		tenant = newTenant;
		status = StatusType::Occupied;
	}

	void removeTenant()
	{
		if (tenant == nullptr)
		{
			throw std::invalid_argument("Щандът няма наемател.");
		}
		if (status != StatusType::Occupied)
		{
			throw std::invalid_argument("Щандът не е зает.");
		}
		tenant = nullptr;
		status = StatusType::Available;
	}

	MarketStall() = default;

	MarketStall(int id, SectorType sector, double area, double rentPerSquareMeter)
		: id(validateId(id)), sector(validateSector(sector)), area(validateArea(area)),
		rentPerSquareMeter(validateRentPerSquareMeter(rentPerSquareMeter)) {
	}

	MarketStall(int id, SectorType sector, double area, double rentPerSquareMeter, StatusType initialStatus)
		: MarketStall(id, sector, area, rentPerSquareMeter)
	{
		if (initialStatus == StatusType::Occupied)
			throw std::invalid_argument("Щандът не може да е зает без наемател.");
		status = validateStatus(initialStatus);
	}

	friend std::ostream& operator<<(std::ostream& os, const MarketStall& stall) {

		os << "Идентификационен номер: " << stall.getId() << std::endl;
		os << "Сектор: " << toString(stall.getSector()) << std::endl;
		os << "Статус: " << toString(stall.getStatus()) << std::endl;
		os << "Площ: " << stall.getArea() << " кв.м" << std::endl;
		os << "Наем на кв.м.: " << stall.getRentPerSquareMeter() << " кв.м." << std::endl;
		if (stall.getTenant() != nullptr)
		{
			os << "Наемател:" << std::endl;
			os << "		" << *stall.getTenant() << std::endl;
		}
		return os;
	}

};

class StallInvoice
{

private:
	int invoiceNumber = 0;
	Period invoicePeriod;
	double rentAmount = 0;
	double electricityUsage = 0; // Текущо показание от електромер
	double previousElectricityUsage = 0; // Предишно показание от електромер
	double waterUsage = 0; // Текущо показание от водомер
	double previousWaterUsage = 0; // Предишно показание от водомер
	double consumedResources = 0;
	double garbageFee = 0;
	double totalAmount = 0;
	bool paymentStatus = false;

	MarketStall* stall = nullptr;
	Tenant* tenant = nullptr;

	static int validateInvoiceNumber(int newInvoiceNumber) {
		if (newInvoiceNumber <= 0) {
			throw std::invalid_argument("Невалиден вход. Номерът на фактурата не може да бъде 0 или отрицателно число.");
		}
		return newInvoiceNumber;
	}

	void recalculate() {
		if (stall == nullptr) return;
		rentAmount = invoicePeriod.getPeriodInMonths() * stall->getRentPerSquareMeter() * stall->getArea();
		consumedResources = (electricityUsage - previousElectricityUsage) * electricityPrice
			+ (waterUsage - previousWaterUsage) * waterPrice;
		totalAmount = rentAmount + consumedResources + garbageFee;
	}

	static void validateReadings(double previous, double current) {
		if (previous < 0 || !(current >= previous))   
			throw std::invalid_argument("Невалидни показания: предишното не може да е отрицателно, а текущото не може да е по-малко от предишното.");
	}

	static double validateGarbageFee(double newGarbageFee) {
		if (newGarbageFee < 0) {
			throw std::invalid_argument("Невалиден вход. Таксата за боклук не може да бъде отрицателно число.");
		}
		return newGarbageFee;
	}

public:
	
	int getInvoiceNumber() const { return invoiceNumber; }
	Period getInvoicePeriod() const { return invoicePeriod; }
	double getRentAmount() const { return rentAmount; }
	double getElectricityUsage() const { return electricityUsage; }
	double getPreviousElectricityUsage() const { return previousElectricityUsage; }
	double getWaterUsage() const { return waterUsage; }
	double getPreviousWaterUsage() const { return previousWaterUsage; }
	double getConsumedResources() const { return consumedResources; }
	double getGarbageFee() const { return garbageFee; }
	double getTotalAmount() const { return totalAmount; }
	bool getPaymentStatus() const { return paymentStatus; }
	MarketStall* getStall() const { return stall; }
	Tenant* getTenant() const { return tenant; }

	void setInvoiceNumber(int newInvoiceNumber) { invoiceNumber = validateInvoiceNumber(newInvoiceNumber); }

	void setInvoicePeriod(Period newInvoicePeriod) { invoicePeriod = newInvoicePeriod; recalculate(); }

	void setGarbageFee(double newGarbageFee) { garbageFee = validateGarbageFee(newGarbageFee); recalculate(); }

	void setPaymentStatus(bool newPaymentStatus) { paymentStatus = newPaymentStatus; }

	void setElectricityReadings(double previous, double current) {
		validateReadings(previous, current);
		previousElectricityUsage = previous;
		electricityUsage = current;
		recalculate();
	}

	void setWaterReadings(double previous, double current) {
		validateReadings(previous, current);
		previousWaterUsage = previous;
		waterUsage = current;
		recalculate();
	}

	StallInvoice() = default;

	StallInvoice(int number, const Period& period,
		double prevElectricity, double currElectricity,
		double prevWater, double currWater,
		double garbage, MarketStall* stallPtr, Tenant* tenantPtr)
		: invoiceNumber(validateInvoiceNumber(number)), invoicePeriod(period),
		stall(stallPtr), tenant(tenantPtr)
	{
		if (stall == nullptr || tenant == nullptr)
			throw std::invalid_argument("Фактурата трябва да има щанд и наемател.");
		setElectricityReadings(prevElectricity, currElectricity);
		setWaterReadings(prevWater, currWater);
		setGarbageFee(garbage);        
	}

	//Фактура без показания.
	StallInvoice(int number, const Period& period, MarketStall* stallPtr, Tenant* tenantPtr)
		: StallInvoice(number, period, 0, 0, 0, 0, 0, stallPtr, tenantPtr) {
	}

	void shortPrint(std::ostream& os) const {
		if (stall == nullptr) {
			os << "Фактура #" << invoiceNumber << " | Няма свързан щанд\n";
			return;
		}

		const auto oldFlags = os.flags();
		const auto oldPrecision = os.precision();

		os << std::fixed << std::setprecision(2);
		os << "#" << invoiceNumber
			<< " | Период: " << invoicePeriod
			<< " | Щанд #" << stall->getId()
			<< " | Наемател: " << (tenant != nullptr ? tenant->getEGN() : "Няма")
			<< " | Сума: " << getTotalAmount() << " EUR"
			<< " | " << (paymentStatus ? "Платена" : "Неплатена")
			<< '\n';

		os.precision(oldPrecision);
		os.flags(oldFlags);
	}

	friend std::ostream& operator<<(std::ostream& os, const StallInvoice& invoice) {
		if (invoice.getStall() != nullptr)
		{
			const auto oldFlags = os.flags();
			const auto oldPrecision = os.precision();
			
			os << std::fixed << std::setprecision(2);

			os << "Фактура #" << invoice.getInvoiceNumber() << " за период " << invoice.getInvoicePeriod() << std::endl;
			os << "Щанд: " << std::endl;
			os << "		" << "Идентификационен номер: " << invoice.getStall()->getId() << std::endl;
			os << "		" << "Сектор: " << toString(invoice.getStall()->getSector()) << std::endl;
			os << "		" << "Отчетен разход на електричество: " << std::endl;
			os << "			" << "Предишно показание: " << invoice.getPreviousElectricityUsage() << " kWh" << std::endl;
			os << "			" << "Текущо показание: " << invoice.getElectricityUsage() << " kWh" << std::endl;
			os << "		" << "Отчетен разход на вода: " << std::endl;
			os << "			" << "Предишно показание: " << invoice.getPreviousWaterUsage() << " куб.м." << std::endl;
			os << "			" << "Текущо показание: " << invoice.getWaterUsage() << " куб.м." << std::endl;
			os << "		" << "Разход за електричество и вода: " << invoice.getConsumedResources() << " EUR" << std::endl;
			os << "		" << "Такса за боклук: " << invoice.getGarbageFee() << " EUR" << std::endl;
			os << "		" << "Наем за периода: " << invoice.getRentAmount() << " EUR" << std::endl;
			if (invoice.getTenant() != nullptr)
			{
				os << "Наемател:" << std::endl;
				os << "		" << *invoice.getTenant() << std::endl;
			}
			os << "Сума за плащане: " << invoice.getTotalAmount() << " EUR" << std::endl;
			os << "Статус на плащане: " << (invoice.getPaymentStatus() ? "Платена" : "Неплатена") << std::endl;
			os.precision(oldPrecision);
			os.flags(oldFlags);
		}
		else
		{
			os << "Фактурата няма свързан щанд.";
		}
		return os;
	}
};

static int parseStringToInt(const std::string& text) { // Не работи с отрицателни числа, защото няма нужда от parse-ване на такива.
	if (text.empty()) {
		throw std::runtime_error("Невалиден вход. Стойността е празна.");
	}
	for (char c : text)
	{
		if (!isdigit(static_cast<unsigned char>(c))) // static_cast<unsigned char> е нужен, защото isdigit не работи с отрицателни числа.
		{
			throw std::runtime_error("Невалиден вход. Стойността трябва да съдържа само цифри.");
		}
	}
	return std::stoi(text);
}

static double parseStringToDouble(std::string text) { // Не работи с отрицателни числа, защото няма нужда от parse-ване на такива.
	if (text.empty()) {
		throw std::runtime_error("Невалиден вход. Стойността е празна.");
	}
	int counter = 0;
	for (char& c : text)
	{
		if (c == ',')
		{
			c = '.';
			
		}
		if (c == '.')
		{
			counter++;
			if (counter > 1)
			{
				throw std::invalid_argument("Невалиден вход. Не може да има повече от един десетичен разделител.");
			}
		}
		if (!isdigit(static_cast<unsigned char>(c)) && c != '.')
		{
			throw std::runtime_error("Невалиден вход. Стойността трябва да съдържа само цифри.");
		}
	}

	if (text == "." || text.back() == '.') {
		throw std::invalid_argument("Невалиден вход. Непълен запис.");
	}

	return std::stod(text);
}

class MarketManager
{

private:

	std::map <int, MarketStall> marketStalls;
	std::vector <StallInvoice> invoices;
	std::map <std::string, Tenant> tenants; // За ключ ползвам ЕГН
	int nextInvoiceNumber = 1; // Използвам го за следене на номерата на фактурите. При генериране на нова фактура се увеличава с 1.

public:

	const std::map <int, MarketStall>& getMarketStalls() const {
		return marketStalls;
	}

	bool containsMarketStall(int id) const {
		return marketStalls.find(id) != marketStalls.end();
	}

	const MarketStall& findMarketStall(int id) const {
		//Метод, за търсене на щанд по id.
		//Съществува -> връща с референция, не съществува -> exception. Върнатия обект не може да се модифицира.
		auto stall = marketStalls.find(id);
		if (stall == marketStalls.end())
		{
			throw std::invalid_argument("Невалиден вход. Не съществува щанд с такъв идентификационен номер.");
		}
		else
		{
			return stall->second;
		}
	}

	MarketStall& findMarketStall(int id) {
		// Override-нах метода, за да може да се модифицира обекта, т.е. махнах const.
		auto stall = marketStalls.find(id);
		if (stall == marketStalls.end())
		{
			throw std::invalid_argument("Невалиден вход. Не съществува щанд с такъв идентификационен номер.");
		}
		else
		{
			return stall->second;
		}
	}

	bool containsTenant(const std::string& egn) const {
		return tenants.find(egn) != tenants.end();
	}

	Tenant& findTenant(const std::string& egn) {
		//Метод, за търсене на наемател по ЕГН.
		//Съществува -> връща с референция, не съществува -> exception.
		auto tenant = tenants.find(egn);
		if (tenant == tenants.end())
		{
			throw std::invalid_argument("Невалиден вход. Не съществува наемател с такова ЕГН.");
		}
		else
		{
			return tenant->second;
		}
	}

	const Tenant& findTenant(const std::string& egn) const {
		auto tenant = tenants.find(egn);
		if (tenant == tenants.end())
		{
			throw std::invalid_argument("Невалиден вход. Не съществува наемател с такова ЕГН.");
		}
		else
		{
			return tenant->second;
		}
	}

	void assignTenantToStall(int stallId, const std::string& tenantEGN) {
		MarketStall& stall = findMarketStall(stallId);
		Tenant& tenant = findTenant(tenantEGN);
		stall.assignTenant(&tenant);
	}

	void freeStall(int stallId) {
		findMarketStall(stallId).removeTenant();
	}

	void addMarketStall(MarketStall newStall) {
		if (containsMarketStall(newStall.getId()))
		{
			throw std::invalid_argument("Невалиден вход. Вече има такъв щанд.");
		}
		if (newStall.getTenant() != nullptr)
		{
			throw std::invalid_argument("Невалиден вход. Наемател се добавя след добавяне на щанд.");
		}
		if (newStall.getStatus() == StatusType::Occupied)
		{
			throw std::invalid_argument("Невалиден вход. Статусът на щанда трябва да е СВОБОДЕН или В РЕМОНТ. Статусът може да бъде променен след добавяне.");
		}
		marketStalls.insert({ newStall.getId(), newStall });
	}

	const std::map <std::string, Tenant>& getTenants() const {
		return tenants;
	}

	void addTenant(const Tenant& newTenant) {
		//Добавяне на наемател, ако не съяествува такъв.
		if (newTenant.getEGN() == "")
		{
			throw std::invalid_argument("Невалиден вход. Наематалят трябва да има ЕГН или ЕИК.");
		}
		auto tenant = tenants.find(newTenant.getEGN());
		if (tenant != tenants.end())
		{
			throw std::invalid_argument("Невалиден вход. Вече има такъв наемател.");
		}
		tenants.insert({newTenant.getEGN(), newTenant});
	}

	const std::vector <StallInvoice>& getInvoices() const {
		return invoices;
	}

	int findInvoice(int invoiceNumber) const {
		//Метод за търсене на фактура по номер.
		for (int i = 0; i < static_cast<int>(invoices.size()); i++) //Използвам static_cast<int>, за да избегна предупреждения за сравнение на signed и unsigned int.
		{
			if (invoices[i].getInvoiceNumber() == invoiceNumber)
			{
				return i;
			}
		}
		return -1;
	}

	void removeInvoice(int num) {
		//Премахване на фактура, ако съществува такава.
		int i = findInvoice(num);
		if (i != -1)
		{
			invoices.erase(invoices.begin() + i);
		}
		else
		{
			throw std::invalid_argument("Невалиден вход. Не съществува такава фактура.");
		}
	}

	int generateInvoice(const Period& period, int stallId,
		double currElectricity, double currWater, double garbage) { 
		MarketStall& stall = findMarketStall(stallId);

		if (stall.getTenant() == nullptr || stall.getStatus() != StatusType::Occupied) {
			throw std::invalid_argument("Невалиден вход. Щандът не е зает или няма наемател.");
		}

		if (!stall.getTenant()->getContractPeriod().contains(period)) {
			throw std::invalid_argument("Невалиден вход. Периодът на фактурата не е в рамките на договора на наемателя.");
		}

		int thisStart = period.getStartYear() * 12 + period.getStartMonth();
		bool hasPreviousInvoice = false;
		int lastEndPeriod = 0;
		StallInvoice lastInvoice;

		for (const StallInvoice& invoice : invoices) {
			if (invoice.getStall() != nullptr && invoice.getStall()->getId() == stallId) {
				const Period& existingPeriod = invoice.getInvoicePeriod();

				if (existingPeriod.overlaps(period)) {
					throw std::invalid_argument("Невалиден вход. Вече съществува фактура за този или застъпващ се период.");
				}

				int existingEnd = existingPeriod.getEndYear() * 12 + existingPeriod.getEndMonth();
				if (existingEnd < thisStart && (!hasPreviousInvoice || existingEnd > lastEndPeriod)) {
					lastInvoice = invoice;
					lastEndPeriod = existingEnd;
					hasPreviousInvoice = true;
				}
			}
		}

		double prevElectricity = hasPreviousInvoice ? lastInvoice.getElectricityUsage() : 0;
		double prevWater = hasPreviousInvoice ? lastInvoice.getWaterUsage() : 0;

		StallInvoice newInvoice(nextInvoiceNumber, period, prevElectricity, currElectricity, prevWater, currWater, garbage, &stall, stall.getTenant());
		invoices.push_back(newInvoice);
		return nextInvoiceNumber++;
	}

	void setInvoiceAsPaid(int invoiceNumber) {
		int index = findInvoice(invoiceNumber);
		if (index == -1) {
			throw std::invalid_argument("Невалиден вход. Не съществува такава фактура.");
		}
		invoices[index].setPaymentStatus(true);
	}

	std::map<int,MarketStall> getFreeStallsBySector(SectorType sector) const {
		std::map<int,MarketStall> freeStalls;
		for (const auto& [id, stall] : marketStalls) {
			if (stall.getSector() == sector && stall.getStatus() == StatusType::Available) {
				freeStalls[id] = stall;
			}
		}
		return freeStalls;
	}

	std::vector<StallInvoice> getUnpaidInvoices() const {
		std::vector<StallInvoice> unpaidInvoices;
		std::copy_if(invoices.begin(), invoices.end(), std::back_inserter(unpaidInvoices),
			[](const StallInvoice& invoice) { return !invoice.getPaymentStatus(); });
		return unpaidInvoices;
	}

	std::vector<Tenant> getTenantsWithUnpaidInvoices() const {
		std::vector<Tenant> unpaid;
		std::vector<StallInvoice> unpaidInvoices = getUnpaidInvoices();
		for (const StallInvoice& invoice : unpaidInvoices) {
			const Tenant* tenant = invoice.getTenant();
			if (tenant != nullptr) {
				bool alreadyAdded = std::any_of(unpaid.begin(), unpaid.end(), [tenant](const Tenant& t) {
					return t.getEGN() == tenant->getEGN();
					});
				if (!alreadyAdded)
				{
					unpaid.push_back(*tenant);
				}
			}
		}
		return unpaid;
	}

	double totalRevenueForMonth(int year, int month) const {
		Period revenuePeriod(year, month, year, month);
		return std::accumulate(invoices.begin(), invoices.end(), 0.0, [revenuePeriod](double sum, const StallInvoice& invoice) {
				const Period& period = invoice.getInvoicePeriod();
				if (invoice.getPaymentStatus() && period.contains(revenuePeriod)) {
					// Прихода се изчислява само за фактури, които са платени. Периодът им трябва да е в рамките на зададения период.
					int months = period.getPeriodInMonths();
					return sum + (months > 0 ? invoice.getTotalAmount() / months : 0.0);
				}
				return sum;
			});
	}

	void saveTenantsToFile(const std::string& filename) const {
		std::ofstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде записан.");
		}
		file << std::setprecision(12);
		for (const auto& [egn, tenant] : tenants) {
			file << tenant.getEGN() << ";" << tenant.getName() << ";" << tenant.getPhone() << ";"
				<< tenant.getCertificateNumber() << ";" << tenant.getContractPeriod().getStartYear() << ";"
				<< tenant.getContractPeriod().getStartMonth() << ";" << tenant.getContractPeriod().getEndYear() << ";"
				<< tenant.getContractPeriod().getEndMonth() << '\n';
		}
		file.close();
		if (!file)
		{
			throw std::runtime_error("Възника грешка при запис във файла: " + filename);
		}
	}

	void saveStallsToFile(const std::string& filename) const {
		std::ofstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде записан.");
		}
		file << std::setprecision(12);
		for (const auto& [id, stall] : marketStalls) {
			file << stall.getId() << ";" << static_cast<int>(stall.getSector()) << ";" << stall.getArea() << ";"
				<< stall.getRentPerSquareMeter() << ";" << static_cast<int>(stall.getStatus()) << ";"
				<< (stall.getTenant() ? stall.getTenant()->getEGN() : "-") << '\n'; // Използвам "-" ако няма наемател.
		}
		file.close();
		if (!file)
		{
			throw std::runtime_error("Възника грешка при запис във файла: " + filename);
		}
	}

	void saveInvoicesToFile(const std::string& filename) const {
		std::ofstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде записан.");
		}
		file << std::setprecision(12);
		for (const StallInvoice& invoice : invoices) {
			file << invoice.getInvoiceNumber() << ";" << invoice.getStall()->getId() << ";" << invoice.getTenant()->getEGN() << ";"
				<< invoice.getInvoicePeriod().getStartYear() << ";" << invoice.getInvoicePeriod().getStartMonth() << ";"
				<< invoice.getInvoicePeriod().getEndYear() << ";" << invoice.getInvoicePeriod().getEndMonth() << ";"
				<< invoice.getPreviousElectricityUsage() << ";" << invoice.getElectricityUsage() << ";"
				<< invoice.getPreviousWaterUsage() << ";" << invoice.getWaterUsage() << ";"
				<< invoice.getGarbageFee() << ";" << (invoice.getPaymentStatus() ? "1" : "0") << '\n';
		}
		file.close();
		if (!file) 
		{
			throw std::runtime_error("Възника грешка при запис във файла: " + filename); 
		}
	}

	void readTenants (const std::string& filename) {
		std::ifstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде отворен.");
		}
		std::string line;
		int lineNumber = 0;
		while (std::getline(file, line)) {
			lineNumber++;
			if (!line.empty() && line.back() == '\r') line.pop_back();
			// Премахваме \r, ако има такъв, защото в Windows редовете завършват с \r\n, а getline() премахва само \n.
			if (line.empty()) continue;
			std::stringstream ss(line);
			std::vector<std::string> vec;
			try
			{
				std::string word;
				while (std::getline(ss,word,';'))
				{
					vec.push_back(word);
					
				}
				if (vec.size() != 8) {
					throw std::runtime_error("Невалиден брой полета.");
				}
				Tenant tenant(vec[0], vec[1], vec[2], parseStringToInt(vec[3]), Period(parseStringToInt(vec[4]), parseStringToInt(vec[5]), parseStringToInt(vec[6]), parseStringToInt(vec[7])));
				addTenant(tenant);
			}
			catch (const std::exception& e)
			{
				throw std::runtime_error("Грешка при четене на данни от файл: " + filename + " на ред " + std::to_string(lineNumber) + ": " + e.what());
			}
			
		}
	}

	void readStalls(const std::string& filename) {
		std::ifstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде отворен.");
		}
		std::string line;
		int lineNumber = 0;
		while (std::getline(file, line)) {
			lineNumber++;
			if (!line.empty() && line.back() == '\r') line.pop_back();
			// Премахваме \r, ако има такъв, защото в Windows редовете завършват с \r\n, а getline() премахва само \n.
			if (line.empty()) continue;
			std::stringstream ss(line);
			std::vector<std::string> vec;
			try
			{
				std::string word;
				while (std::getline(ss, word, ';'))
				{
					vec.push_back(word);
				}
				if (vec.size() != 6) {
					throw std::runtime_error("Невалиден брой полета.");
				}

				SectorType sector = static_cast<SectorType>(parseStringToInt(vec[1]));
				StatusType status = static_cast<StatusType>(parseStringToInt(vec[4]));

				Tenant* tenantPtr = nullptr;
				if (vec[5] != "-") {
					if (!containsTenant(vec[5])) {
						throw std::runtime_error("Наемателят с ЕГН/ЕИК " + vec[5] + " не съществува.");
					}
					tenantPtr = &findTenant(vec[5]);
				}
				if (status == StatusType::Occupied && tenantPtr != nullptr)
				{
					MarketStall stall(parseStringToInt(vec[0]), sector, parseStringToDouble(vec[2]), parseStringToDouble(vec[3]), StatusType::Available);
					addMarketStall(stall);
					assignTenantToStall(stall.getId(), tenantPtr->getEGN());
				}
				else if (status == StatusType::Occupied && tenantPtr == nullptr)
				{
					throw std::runtime_error("Щандът не може да бъде зает без наемател.");
				}
				else if (status != StatusType::Occupied && tenantPtr != nullptr)
				{
					throw std::runtime_error("Щандът не може да бъде свободен или в ремонт и да има наемател.");
				}
				else
				{
					MarketStall stall(parseStringToInt(vec[0]), sector, parseStringToDouble(vec[2]), parseStringToDouble(vec[3]), status);
					addMarketStall(stall);
				}
			}
			catch (const std::exception& e)
			{
				throw std::runtime_error("Грешка при четене на данни от файл: " + filename + " на ред " + std::to_string(lineNumber) + ": " + e.what());
			}
		}
	}

	void readInvoices(const std::string& filename) {
		std::ifstream file(filename);
		if (!file)
		{
			throw std::runtime_error("Файлът " + filename + " не може да бъде отворен.");
		}
		std::string line;
		int lineNumber = 0;
		while (std::getline(file, line)) {
			lineNumber++;
			if (!line.empty() && line.back() == '\r') line.pop_back();
			// Премахваме \r, ако има такъв, защото в Windows редовете завършват с \r\n, а getline() премахва само \n.
			if (line.empty()) continue;
			std::stringstream ss(line);
			std::vector<std::string> vec;
			try
			{
				std::string word;
				while (std::getline(ss, word, ';'))
				{
					vec.push_back(word);
				}
				if (vec.size() != 13) {
					throw std::runtime_error("Невалиден брой полета.");
				}
				int number = std::stoi(vec[0]);

				if (findInvoice(number) != -1)
				{
					throw std::runtime_error("Вече съществува фактура с номер " + std::to_string(number) + ".");
				}

				MarketStall& stall = findMarketStall(parseStringToInt(vec[1]));
				Tenant& tenant = findTenant(vec[2]);
				StallInvoice invoice(number, Period(parseStringToInt(vec[3]), parseStringToInt(vec[4]), parseStringToInt(vec[5]), parseStringToInt(vec[6])),
					parseStringToDouble(vec[7]), parseStringToDouble(vec[8]), parseStringToDouble(vec[9]), parseStringToDouble(vec[10]),
					parseStringToDouble(vec[11]), &stall, &tenant);
				
				if (vec[12] == "1")
				{
					invoice.setPaymentStatus(true);
				}
				else if (vec[12] == "0")
				{
					invoice.setPaymentStatus(false);
				}
				else
				{
					throw std::runtime_error("Невалиден вход. Статусът на плащане трябва да е 0 или 1.");
				}

				if (number >= nextInvoiceNumber) {
					nextInvoiceNumber = number + 1;
				}

				invoices.push_back(invoice);
			}
			catch (const std::exception& e)
			{
				throw std::runtime_error("Грешка при четене на данни от файл: " + filename + " на ред " + std::to_string(lineNumber) + ": " + e.what());
			}
		}
	}

	void readAll(const std::string& tenantsFile, const std::string& stallsFile, const std::string& invoicesFile) {
		try
		{
			tenants.clear();
			marketStalls.clear();
			invoices.clear();
			nextInvoiceNumber = 1;
			readTenants(tenantsFile);
			readStalls(stallsFile);
			readInvoices(invoicesFile);
		}
		catch (const std::exception& e)
		{
			tenants.clear();
			marketStalls.clear();
			invoices.clear();
			nextInvoiceNumber = 1;
			throw std::runtime_error(std::string(e.what()));
		}
	}

	void saveAll(const std::string& tenantsFile, const std::string& stallsFile, const std::string& invoicesFile) const {
		saveTenantsToFile(tenantsFile);
		saveStallsToFile(stallsFile);
		saveInvoicesToFile(invoicesFile);
	}

	MarketManager() = default;

	explicit MarketManager(const std::vector<MarketStall>& initialStalls) {
		for (const MarketStall& s : initialStalls) addMarketStall(s);
	}

	MarketManager(const MarketManager&) = delete;
	MarketManager& operator=(const MarketManager&) = delete;

};

int main()
{
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
	MarketManager manager;
	while (true)
	{
		try
		{
			std::cout << "\n========== MARKET MANAGER ==========\n\n";

			std::cout << "\n __  __    _    ____  _  _______ _____   __  __    _    _   _    _    ____ _____ ____ \n";
			std::cout << "|  \\/  |  / \\  |  _ \\| |/ / ____|_   _| |  \\/  |  / \\  | \\ | |  / \\  / ___| ____|  _ \\\n";
			std::cout << "| |\\/| | / _ \\ | |_) | ' /|  _|   | |   | |\\/| | / _ \\ |  \\| | / _ \\| |  _|  _| | |_) |\n";
			std::cout << "| |  | |/ ___ \\|  _ <| . \\| |___  | |   | |  | |/ ___ \\| |\\  |/ ___ \\ |_| | |___|  _ < \n";
			std::cout << "|_|  |_/_/   \\_\\_| \\_\\_|\\_\\_____| |_|   |_|  |_/_/   \\_\\_| \\_/_/   \\_\\____|_____|_| \\_\\\n\n";

			std::cout << "[Добавяне]\n";
			std::cout << " 1. Добавяне на щанд\n";
			std::cout << " 2. Добавяне на наемател\n";

			std::cout << "[Щандове и наематели]\n";
			std::cout << " 3. Промяна на статус на щанд\n";
			std::cout << " 4. Задаване на наемател за щанд\n";
			std::cout << " 5. Освобождаване на щанд\n\n";

			std::cout << "[Фактури и плащания]\n";
			std::cout << " 6. Издаване на фактура\n";
			std::cout << " 7. Отбелязване на фактура като платена\n\n";

			std::cout << "[Справки и преглед]\n";
			std::cout << " 8.  Покажи фактура\n";
			std::cout << " 9.  Покажи всички фактури\n";
			std::cout << " 10. Покажи всички неплатени фактури\n";
			std::cout << " 11. Покажи всички наематели с неплатени фактури\n";
			std::cout << " 12. Покажи всички свободни щандове за даден сектор\n";
			std::cout << " 13. Покажи всички щандове\n";
			std::cout << " 14. Покажи всички наематели\n";
			std::cout << " 15. Покажи всички фактури за даден наемател\n";
			std::cout << " 16. Приход за месец\n\n";

			std::cout << "[Файлове и изход]\n";
			std::cout << " 17. Запис на данните във файлове\n";
			std::cout << " 18. Зареждане на данните от файлове\n";
			std::cout << " 0.  Изход (със запис)\n";

			std::cout << "------------------------------------\n";
			std::cout << "Изберете опция: ";

			std::string input;
			std::getline(std::cin, input);
			const int option = parseStringToInt(input);

			switch (option) {
			case 1: { // Добавяне на щанд
				std::string line;

				std::cout << "Въведете номер на щанд: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				std::cout << "Въведете код на сектор (число):\n";
				std::cout << "1. Плодове и зеленчуци\n";
				std::cout << "2. Млечни продукти\n";
				std::cout << "3. Месо\n";
				std::cout << "4. Ръчно изработени изделия\n";
				std::getline(std::cin, line);
				SectorType sector = static_cast<SectorType>(parseStringToInt(line));

				std::cout << "Въведете площ (кв. м): ";
				std::getline(std::cin, line);
				double area = parseStringToDouble(line);

				std::cout << "Въведете наем на кв. м: ";
				std::getline(std::cin, line);
				double rentPerSqm = parseStringToDouble(line);

				std::cout << "Въведете начален статус (число):\n";
				std::cout << "1. Свободен\n";
				std::cout << "2. В ремонт\n";
				std::getline(std::cin, line);

				if (line == "1" || line == "2") {
					StatusType initialStatus = static_cast<StatusType>(parseStringToInt(line) -1);
					MarketStall stall(id, sector, area, rentPerSqm, initialStatus);
					manager.addMarketStall(stall);
				}
				else {
					MarketStall stall(id, sector, area, rentPerSqm);
					manager.addMarketStall(stall);
				}

				std::cout << "Щандът бе добавен успешно.\n";
				break;
			}
			case 2: { // Добавяне на наемател
				std::string line;

				std::cout << "Въведете ЕГН/ЕИК: ";
				std::getline(std::cin, line);
				std::string egn = line;

				std::cout << "Въведете име: ";
				std::getline(std::cin, line);
				std::string name = line;

				std::cout << "Въведете телефон: ";
				std::getline(std::cin, line);
				std::string phone = line;

				std::cout << "Въведете номер на сертификат: ";
				std::getline(std::cin, line);
				int certificate = parseStringToInt(line);

				std::cout << "Искате ли да въведете период на договора? (Y - Да, N - Не): ";
				std::getline(std::cin, line);

				if (line == "Y") {
					std::cout << "Въведете начален месец: ";
					std::getline(std::cin, line);
					int startMonth = parseStringToInt(line);

					std::cout << "Въведете начална година: ";
					std::getline(std::cin, line);
					int startYear = parseStringToInt(line);

					std::cout << "Въведете краен месец: ";
					std::getline(std::cin, line);
					int endMonth = parseStringToInt(line);

					std::cout << "Въведете крайна година: ";
					std::getline(std::cin, line);
					int endYear = parseStringToInt(line);

					Period contract(startYear, startMonth, endYear, endMonth);
					Tenant tenant(egn, name, phone, certificate, contract);
					manager.addTenant(tenant);
				}
				else if (line == "N")
				{
					Tenant tenant(egn, name, phone, certificate);
					manager.addTenant(tenant);
				}
				else
				{
					throw std::invalid_argument("Невалиден вход.");
				}

				std::cout << "Наемателят бе добавен успешно.\n";
				break;
			}
			case 3: { // Промяна на статус на щанд
				std::string line;

				std::cout << "Въведете статус (число):\n";
				std::cout << "1. Свободен\n";
				std::cout << "2. В ремонт\n";
				std::cout << "Ако желаете да зададете статус \"Зает\", моля извършете го чрез опция 4. Задаване на наемател за щанд.";

				std::getline(std::cin, line);
				while (line != "1" && line != "2") {
					std::cout << "Невалиден вход. Статусът може да бъде само 1 или 2. Въведете отново. \n";
					std::cout << "1. Свободен\n";
					std::cout << "2. В ремонт\n";
					std::getline(std::cin, line);

				}

				std::string status = line;

				std::cout << "Въведете номер на щанд: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				manager.findMarketStall(id).setStatus(static_cast<StatusType>(parseStringToInt(status)-1));
				std::cout << "Статусът бе променен успешно.\n";

				break;
			}
			case 4: { // Задаване на наемател за щанд
				std::string line;

				std::cout << "Въведете номер на щанд: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				std::cout << "Въведете ЕГН/ЕИК на наемателя: ";
				std::getline(std::cin, line);
				std::string egn = line;

				manager.findMarketStall(id).assignTenant(&manager.findTenant(egn));
				std::cout << "Наемателят бе зададен успешно.\n";
				break;
			}
			case 5: { // Освобождаване на щанд
				std::string line;

				std::cout << "Въведете номер на щанд: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				manager.findMarketStall(id).removeTenant();
				std::cout << "Щандът бе освободен успешно.\n";

				break;
			}
			case 6: { // Издаване на фактура
				std::string line;

				std::cout << "Въведете номер на щанд: ";
				std::getline(std::cin, line);
				int stallId = parseStringToInt(line);

				std::cout << "Въведете начален месец: ";
				std::getline(std::cin, line);
				int startMonth = parseStringToInt(line);

				std::cout << "Въведете начална година: ";
				std::getline(std::cin, line);
				int startYear = parseStringToInt(line);

				std::cout << "Въведете краен месец: ";
				std::getline(std::cin, line);
				int endMonth = parseStringToInt(line);

				std::cout << "Въведете крайна година: ";
				std::getline(std::cin, line);
				int endYear = parseStringToInt(line);

				std::cout << "Въведете текущо показание за електричество: ";
				std::getline(std::cin, line);
				double currElectricity = parseStringToDouble(line);

				std::cout << "Въведете текущо показание за вода: ";
				std::getline(std::cin, line);
				double currWater = parseStringToDouble(line);

				std::cout << "Въведете такса за боклук: ";
				std::getline(std::cin, line);
				double garbage = parseStringToDouble(line);

				Period period(startYear, startMonth, endYear, endMonth);
				int invoiceNumber = manager.generateInvoice(period, stallId, currElectricity, currWater, garbage);

				int index = manager.findInvoice(invoiceNumber);
				if (index != -1) {
					std::cout << "Фактура #" << invoiceNumber << " беше издадена успешно.\n";
				}
				break;
			}
			case 7: { // Отбелязване на фактура като платена
				std::string line;

				std::cout << "Въведете номер на фактура: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				manager.setInvoiceAsPaid(id);

				break;
			}
			case 8: { // Покажи фактура
				std::string line;

				std::cout << "Въведете номер на фактура: ";
				std::getline(std::cin, line);
				int id = parseStringToInt(line);

				for (const StallInvoice& invoice : manager.getInvoices())
				{
					if (invoice.getInvoiceNumber() == id)
					{
						std::cout << invoice;
					}
				}

				break;
			}
			case 9: { // Покажи всички фактури
				std::cout << "Фактури: \n";
				for (const StallInvoice& invoice : manager.getInvoices())
				{
					invoice.shortPrint(std::cout);
					std::cout << "\n";
				}
				break;
			}
			case 10: { // Покажи всички неплатени фактури
				std::cout << "Неплатени фактури: \n";
				for (const StallInvoice& invoice : manager.getUnpaidInvoices())
				{
					invoice.shortPrint(std::cout);
					std::cout << "\n";
				}
				break;
			}
			case 11: { // Покажи всички наематели с неплатени фактури
				std::cout << "Наематели с неплатени фактури: \n";
				for (const Tenant& tenant : manager.getTenantsWithUnpaidInvoices())
				{
					std::cout << tenant;
					std::cout << "\n";
				}
				break;
			}
			case 12: { // Свободни щандове по сектор
				std::string line;

				std::cout << "Въведете код на сектор (число):\n";
				std::cout << "1. Плодове и зеленчуци\n";
				std::cout << "2. Млечни продукти\n";
				std::cout << "3. Месо\n";
				std::cout << "4. Ръчно изработени изделия\n";
				std::getline(std::cin, line);
				SectorType sector = static_cast<SectorType>(parseStringToInt(line)-1);

				std::cout << "Свободни щандове по сектор: \n";
				for (const auto& stall : manager.getFreeStallsBySector(sector))
				{
					std::cout << stall.second;
					std::cout << "\n";
				}
				break;
			}
			case 13: { // Всички щандове
				std::cout << "Всички щандове: \n";
				for (const auto& stall : manager.getMarketStalls())
				{
					std::cout << stall.second;
					std::cout << "\n";
				}
				break;
			}
			case 14: { // Наематели
				std::cout << "Всички наематели: \n";
				for (const auto& tenant : manager.getTenants())
				{
					std::cout << tenant.second;
					std::cout << "\n";
				}
				break;
			}
			case 15: {
				std::string line;

				std::cout << "Въведете ЕГН/ЕИК на наемател: ";
				std::getline(std::cin, line);
				std::string egn = line;
				double sum = 0;
				double sumPaid = 0;

				std::cout << "Всички фактури за наметел с ЕГН: " << egn << ".";

				for (const StallInvoice& invoice : manager.getInvoices())
				{
					if (invoice.getTenant()->getEGN() == egn)
					{
						invoice.shortPrint(std::cout);
						std::cout << "\n";
						sum += invoice.getTotalAmount();
						if (invoice.getPaymentStatus())
						{
							sumPaid += invoice.getTotalAmount();						
						}
					}
				}

				std::cout << "Общо сметки: " << sum << "EUR\n";
				std::cout << "Общо платени сметки: " << sumPaid << "EUR\n";
				std::cout << "Общо неплатени сметки: " << sum - sumPaid << "EUR\n";

				break;
			}
			case 16: { // Приход за месец
				std::string line;

				std::cout << "Въведете месец: ";
				std::getline(std::cin, line);
				int startMonth = parseStringToInt(line);

				std::cout << "Въведете година: ";
				std::getline(std::cin, line);
				int startYear = parseStringToInt(line);

				std::cout << "Приход за " << startMonth << "." << startYear << ":" << manager.totalRevenueForMonth(startYear, startMonth) << " EUR\n";
				break;
			}
			case 17: { // Запис. Има стойности по подразбиране, за да не се налага всеки път да ги пиша при тестване.
				std::string line;
				std::string tenantsFile = "tenants.csv";
				std::string stallsFile = "stalls.csv";
				std::string invoicesFile = "invoices.csv";

				std::cout << "Въведете файл за наематели (напр. tenants.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					tenantsFile = line;
				}

				std::cout << "Въведете файл за щандове (напр. stalls.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					stallsFile = line;
				}

				std::cout << "Въведете файл за фактури (напр. invoices.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					invoicesFile = line;
				}

				manager.saveAll(tenantsFile, stallsFile, invoicesFile);
				std::cout << "Данните бяха записани успешно.\n";
				break;
			}
			case 18: { // Зареждане от файлове. Има стойности по подразбиране, за да не се налага всеки път да ги пиша при тестване.
				std::string line;

				std::string tenantsFile = "tenants.csv";
				std::string stallsFile = "stalls.csv";
				std::string invoicesFile = "invoices.csv";

				std::cout << "Въведете файл за наематели (напр. tenants.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					tenantsFile = line;
				}

				std::cout << "Въведете файл за щандове (напр. stalls.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					stallsFile = line;
				}

				std::cout << "Въведете файл за фактури (напр. invoices.csv): ";
				std::getline(std::cin, line);
				if (!line.empty())
				{
					invoicesFile = line;
				}

				manager.readAll(tenantsFile, stallsFile, invoicesFile);
				std::cout << "Данните бяха заредени успешно.\n";
				break;
			}
			case 0: { // Изход (със или без запис). Има стойности по подразбиране, за да не се налага всеки път да ги пиша при тестване.
				std::string line;

				std::cout << "Желаете ли да запазите данните преди изход? Y/N";
				if (line == "Y")
				{
					std::string tenantsFile = "tenants.csv";
					std::string stallsFile = "stalls.csv";
					std::string invoicesFile = "invoices.csv";

					std::cout << "Въведете файл за наематели (напр. tenants.csv): ";
					std::getline(std::cin, line);
					if (!line.empty())
					{
						tenantsFile = line;
					}

					std::cout << "Въведете файл за щандове (напр. stalls.csv): ";
					std::getline(std::cin, line);
					if (!line.empty())
					{
						stallsFile = line;
					}

					std::cout << "Въведете файл за фактури (напр. invoices.csv): ";
					std::getline(std::cin, line);
					if (!line.empty())
					{
						invoicesFile = line;
					}

					manager.saveAll(tenantsFile, stallsFile, invoicesFile);
					std::cout << "Данните бяха записани успешно.\n";
				}

				std::cout << "Довиждане!";
				return 0;
			}
			default: {

				break;
			}
			}
		}
		catch (const std::exception& е)
		{
			std::cout << "Грешка: " << е.what() << "\n";
		}
	}
}