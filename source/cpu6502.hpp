#pragma once
#include <cstdint>

class Cpu6502 {
public:
    using ReadFn = uint8_t (*)(void*, uint16_t);
    using WriteFn = void (*)(void*, uint16_t, uint8_t);

    struct Bus {
        void* context = nullptr;
        ReadFn read = nullptr;
        WriteFn write = nullptr;
    };

    explicit Cpu6502(Bus bus);

    void reset();
    uint8_t step(); // Execute one instruction; returns consumed CPU cycles.
    void requestNMI();
    void requestIRQ();

    uint16_t pc() const { return PC; }
    uint8_t a() const { return A; }
    uint8_t x() const { return X; }
    uint8_t y() const { return Y; }
    uint8_t sp() const { return SP; }
    uint8_t status() const { return P; }

private:
    enum : uint8_t {
        C = 1 << 0, Z = 1 << 1, I = 1 << 2, D = 1 << 3,
        B = 1 << 4, U = 1 << 5, V = 1 << 6, N = 1 << 7
    };

    Bus bus;
    uint8_t A = 0, X = 0, Y = 0, SP = 0xFD, P = U | I;
    uint16_t PC = 0;
    bool nmiPending = false;
    bool irqPending = false;

    uint8_t read(uint16_t address) const;
    void write(uint16_t address, uint8_t value) const;
    uint16_t fetch16();
    uint16_t zp();
    uint16_t zpx();
    uint16_t zpy();
    uint16_t abs();
    uint16_t absx(bool& crossed);
    uint16_t absy(bool& crossed);
    uint16_t indx();
    uint16_t indy(bool& crossed);
    void push(uint8_t value);
    uint8_t pop();
    void setNZ(uint8_t value);
    bool flag(uint8_t f) const;
    void setFlag(uint8_t f, bool value);
    void compare(uint8_t lhs, uint8_t rhs);
    uint8_t adc(uint8_t value);
    uint8_t sbc(uint8_t value);
    uint8_t asl(uint8_t value);
    uint8_t lsr(uint8_t value);
    uint8_t rol(uint8_t value);
    uint8_t ror(uint8_t value);
    uint8_t branch(bool condition);
    uint8_t interrupt(uint16_t vector, bool brk);
};
