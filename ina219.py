
from machine import Pin, I2C
import ustruct

class INA219:

    # Registers
    CONFIG       = 0x00
    SHUNT_VOLT   = 0x01
    BUS_VOLT     = 0x02
    POWER        = 0x03
    CURRENT      = 0x04
    CALIBRATION  = 0x05

    def __init__(self, i2c=None, scl=5, sda=4,
                 Rsh=0.1, addr=0x40,
                 BRNG=1, PG=3, BADC=3, SADC=3, MODE=7):

        self.addr = addr
        self.Rsh = Rsh
        self.i2c = i2c if i2c else I2C(
            0, scl=Pin(scl), sda=Pin(sda), freq=100000
        )

        # Current LSB = 100 uA (0.1 mA)
        self.current_lsb = 0.0001

        # Calibration register
        self.calibration = int(
            0.04096 / (self.current_lsb * self.Rsh)
        )

        # Configuration register
        config = (
            ((BRNG & 1) << 13) |
            ((PG & 3) << 11) |
            ((BADC & 15) << 7) |
            ((SADC & 15) << 3) |
            (MODE & 7)
        )

        self._write_reg(self.CONFIG, config)
        self._write_reg(self.CALIBRATION, self.calibration)

    def _write_reg(self, reg, value):
        data = ustruct.pack(">H", value)
        self.i2c.writeto(self.addr, bytes([reg]) + data)

    def _read_reg(self, reg):
        self.i2c.writeto(self.addr, bytes([reg]))
        data = self.i2c.readfrom(self.addr, 2)
        return ustruct.unpack(">H", data)[0]

    def readI(self):
        # Current in amperes
        raw = self._read_reg(self.CURRENT)
        if raw & 0x8000:
            raw -= 65536
        return raw * self.current_lsb

    def readV(self):
        # Bus voltage in volts
        raw = self._read_reg(self.BUS_VOLT)
        return (raw >> 3) * 0.004

    def readShuntV(self):
        # Shunt voltage in volts
        raw = self._read_reg(self.SHUNT_VOLT)
        if raw & 0x8000:
            raw -= 65536
        return raw * 0.00001

    def readPower(self):
        # Power in watts
        return self._read_reg(self.POWER) * 0.002

    def read(self):
        return self.readI(), self.readV()
