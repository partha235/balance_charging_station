
from micropython import const
from time import sleep_ms


# ============================================================
# INA3221 REGISTER MAP
# ============================================================

DEFAULT_ADDRESS = const(0x40)

REG_CONFIG = const(0x00)
REG_SHUNT_CH1 = const(0x01)
REG_BUS_CH1 = const(0x02)
REG_SHUNT_CH2 = const(0x03)
REG_BUS_CH2 = const(0x04)
REG_SHUNT_CH3 = const(0x05)
REG_BUS_CH3 = const(0x06)

REG_CRITICAL_CH1 = const(0x07)
REG_WARNING_CH1 = const(0x08)
REG_CRITICAL_CH2 = const(0x09)
REG_WARNING_CH2 = const(0x0A)
REG_CRITICAL_CH3 = const(0x0B)
REG_WARNING_CH3 = const(0x0C)

REG_SHUNT_SUM = const(0x0D)
REG_SHUNT_SUM_LIMIT = const(0x0E)
REG_MASK_ENABLE = const(0x0F)

REG_POWER_VALID_UPPER = const(0x10)
REG_POWER_VALID_LOWER = const(0x11)

REG_MANUFACTURER_ID = const(0xFE)
REG_DIE_ID = const(0xFF)


# ============================================================
# CONFIGURATION BITS
# ============================================================

RESET = const(0x8000)

ENABLE_CH = (None, 0x4000, 0x2000, 0x1000)

AVERAGING = {
    1: 0x0000,
    4: 0x0200,
    16: 0x0400,
    64: 0x0600,
    128: 0x0800,
    256: 0x0A00,
    512: 0x0C00,
    1024: 0x0E00
}

CONVERSION_TIME = {
    140: 0x00,
    204: 0x01,
    332: 0x02,
    588: 0x03,
    1100: 0x04,
    2116: 0x05,
    4156: 0x06,
    8244: 0x07
}

MODE_POWER_DOWN = const(0x00)
MODE_SHUNT_TRIGGERED = const(0x01)
MODE_BUS_TRIGGERED = const(0x02)
MODE_BOTH_TRIGGERED = const(0x03)
MODE_SHUNT_CONTINUOUS = const(0x05)
MODE_BUS_CONTINUOUS = const(0x06)
MODE_BOTH_CONTINUOUS = const(0x07)


# ============================================================
# MASK / ALERT BITS
# ============================================================

SUM_CONTROL_CH = (None, 0x4000, 0x2000, 0x1000)

WARNING_LATCH_ENABLE = const(0x0800)
CRITICAL_LATCH_ENABLE = const(0x0400)

CRITICAL_FLAG_CH = (None, 0x0200, 0x0100, 0x0080)

SUM_ALERT_FLAG = const(0x0040)

WARNING_FLAG_CH = (None, 0x0020, 0x0010, 0x0008)

POWER_ALERT_FLAG = const(0x0004)
TIMING_ALERT_FLAG = const(0x0002)
CONVERSION_READY_FLAG = const(0x0001)


# ============================================================
# DEVICE IDs
# ============================================================

MANUFACTURER_ID = const(0x5449)
DIE_ID = const(0x3220)


# ============================================================
# INA3221 CLASS
# ============================================================

class INA3221:

    SHUNT_LSB = 0.000040       # 40 uV
    BUS_LSB = 0.008            # 8 mV

    def __init__(
        self,
        i2c,
        address=DEFAULT_ADDRESS,
        shunt_resistors=(0.1, 0.1, 0.1),
        configure=True
    ):

        self.i2c = i2c
        self.address = address
        self.shunt_resistors = tuple(shunt_resistors)

        if len(self.shunt_resistors) != 3:
            raise ValueError("Provide three shunt resistances")

        for resistance in self.shunt_resistors:
            if resistance <= 0:
                raise ValueError("Shunt resistance must be positive")

        self.shunt_registers = (
            None, 0x01, 0x03, 0x05
        )

        self.bus_registers = (
            None, 0x02, 0x04, 0x06
        )

        self.critical_registers = (
            None, 0x07, 0x09, 0x0B
        )

        self.warning_registers = (
            None, 0x08, 0x0A, 0x0C
        )

        self.check_device()

        if configure:
            self.configure()


    # ========================================================
    # LOW LEVEL I2C
    # ========================================================

    def _read_register(self, reg):

        data = self.i2c.readfrom_mem(
            self.address, reg, 2
        )

        return (data[0] << 8) | data[1]


    def _write_register(self, reg, value):

        data = bytes((
            (value >> 8) & 0xFF,
            value & 0xFF
        ))

        self.i2c.writeto_mem(
            self.address, reg, data
        )


    def _update_register(self, reg, mask, value):

        current = self._read_register(reg)

        current = (current & ~mask) | (value & mask)

        self._write_register(reg, current)


    @staticmethod
    def _check_channel(channel):

        if channel not in (1, 2, 3):
            raise ValueError("Channel must be 1, 2 or 3")


    # ========================================================
    # DEVICE IDENTIFICATION
    # ========================================================

    def check_device(self):

        manufacturer = self._read_register(
            REG_MANUFACTURER_ID
        )

        die = self._read_register(REG_DIE_ID)

        if manufacturer != MANUFACTURER_ID:
            raise OSError("INA3221 manufacturer ID mismatch")

        if die != DIE_ID:
            raise OSError("INA3221 die ID mismatch")

        return True


    def device_id(self):

        return {
            "manufacturer": self._read_register(
                REG_MANUFACTURER_ID
            ),
            "die": self._read_register(REG_DIE_ID)
        }


    # ========================================================
    # CONFIGURATION
    # ========================================================

    def reset(self):

        self._write_register(REG_CONFIG, RESET)
        sleep_ms(5)


    def configure(
        self,
        averaging=16,
        bus_time=1100,
        shunt_time=1100,
        mode=MODE_BOTH_CONTINUOUS
    ):

        if averaging not in AVERAGING:
            raise ValueError("Invalid averaging value")

        if bus_time not in CONVERSION_TIME:
            raise ValueError("Invalid bus conversion time")

        if shunt_time not in CONVERSION_TIME:
            raise ValueError("Invalid shunt conversion time")

        if mode not in (
            0, 1, 2, 3, 5, 6, 7
        ):
            raise ValueError("Invalid operating mode")

        config = (
            AVERAGING[averaging]
            | (CONVERSION_TIME[bus_time] << 6)
            | (CONVERSION_TIME[shunt_time] << 3)
            | mode
        )

        self._write_register(REG_CONFIG, config)


    def get_configuration(self):

        value = self._read_register(REG_CONFIG)

        return {
            "raw": value,
            "averaging": (value >> 9) & 0x07,
            "bus_conversion": (value >> 6) & 0x07,
            "shunt_conversion": (value >> 3) & 0x07,
            "mode": value & 0x07,
            "channel_1_enabled": bool(value & ENABLE_CH[1]),
            "channel_2_enabled": bool(value & ENABLE_CH[2]),
            "channel_3_enabled": bool(value & ENABLE_CH[3])
        }


    # ========================================================
    # CHANNEL CONTROL
    # ========================================================

    def enable_channel(self, channel, enable=True):

        self._check_channel(channel)

        bit = ENABLE_CH[channel]

        self._update_register(
            REG_CONFIG,
            bit,
            bit if enable else 0
        )


    def is_channel_enabled(self, channel):

        self._check_channel(channel)

        value = self._read_register(REG_CONFIG)

        return bool(value & ENABLE_CH[channel])


    # ========================================================
    # SIGNED REGISTER CONVERSION
    # ========================================================

    @staticmethod
    def _signed_13(value):

        raw = (value >> 3) & 0x1FFF

        if raw & 0x1000:
            raw -= 0x2000

        return raw


    # ========================================================
    # SHUNT VOLTAGE
    # ========================================================

    def shunt_voltage(self, channel):

        self._check_channel(channel)

        raw = self._read_register(
            self.shunt_registers[channel]
        )

        return self._signed_13(raw) * self.SHUNT_LSB


    def shunt_voltage_mV(self, channel):

        return self.shunt_voltage(channel) * 1000


    # ========================================================
    # BUS VOLTAGE
    # ========================================================

    def bus_voltage(self, channel):

        self._check_channel(channel)

        raw = self._read_register(
            self.bus_registers[channel]
        )

        return ((raw >> 3) & 0x1FFF) * self.BUS_LSB


    def bus_voltage_mV(self, channel):

        return self.bus_voltage(channel) * 1000


    # ========================================================
    # CURRENT
    # ========================================================

    def current(self, channel):

        self._check_channel(channel)

        voltage = self.shunt_voltage(channel)

        resistance = self.shunt_resistors[channel - 1]

        return voltage / resistance


    def current_mA(self, channel):

        return self.current(channel) * 1000


    # ========================================================
    # POWER (CALCULATED)
    # ========================================================

    def power(self, channel):

        voltage = self.bus_voltage(channel)

        current = self.current(channel)

        return voltage * current


    def power_mW(self, channel):

        return self.power(channel) * 1000


    # ========================================================
    # COMPLETE CHANNEL DATA
    # ========================================================

    def read_channel(self, channel):

        self._check_channel(channel)

        bus = self.bus_voltage(channel)
        shunt = self.shunt_voltage(channel)
        current = shunt / self.shunt_resistors[channel - 1]
        power = bus * current

        return {
            "channel": channel,
            "enabled": self.is_channel_enabled(channel),
            "bus_voltage_V": bus,
            "shunt_voltage_V": shunt,
            "shunt_voltage_mV": shunt * 1000,
            "current_A": current,
            "current_mA": current * 1000,
            "power_W": power,
            "power_mW": power * 1000
        }


    def read_all(self):

        return [
            self.read_channel(1),
            self.read_channel(2),
            self.read_channel(3)
        ]


    # ========================================================
    # ALERT THRESHOLDS
    # ========================================================

    def _write_shunt_limit(self, reg, voltage):

        # INA3221 limits use signed 13-bit shunt-voltage
        # codes, with the three lowest register bits zero.

        code = int(round(voltage / self.SHUNT_LSB))

        if code < -4096 or code > 4095:
            raise ValueError("Shunt limit out of range")

        encoded = (code & 0x1FFF) << 3

        self._write_register(reg, encoded)


    def set_critical_limit(self, channel, voltage):

        self._check_channel(channel)

        self._write_shunt_limit(
            self.critical_registers[channel],
            voltage
        )


    def set_warning_limit(self, channel, voltage):

        self._check_channel(channel)

        self._write_shunt_limit(
            self.warning_registers[channel],
            voltage
        )


    def set_critical_limit_mV(self, channel, voltage):

        self.set_critical_limit(
            channel, voltage / 1000
        )


    def set_warning_limit_mV(self, channel, voltage):

        self.set_warning_limit(
            channel, voltage / 1000
        )


    # ========================================================
    # ALERT CONFIGURATION
    # ========================================================

    def set_alert_latching(
        self,
        critical=True,
        warning=True
    ):

        value = 0

        if warning:
            value |= WARNING_LATCH_ENABLE

        if critical:
            value |= CRITICAL_LATCH_ENABLE

        self._update_register(
            REG_MASK_ENABLE,
            WARNING_LATCH_ENABLE | CRITICAL_LATCH_ENABLE,
            value
        )


    def set_shunt_sum_channel(self, channel, enable=True):

        self._check_channel(channel)

        bit = SUM_CONTROL_CH[channel]

        self._update_register(
            REG_MASK_ENABLE,
            bit,
            bit if enable else 0
        )


    def alert_status(self):

        value = self._read_register(REG_MASK_ENABLE)

        return {
            "raw": value,
            "critical_ch1": bool(value & CRITICAL_FLAG_CH[1]),
            "critical_ch2": bool(value & CRITICAL_FLAG_CH[2]),
            "critical_ch3": bool(value & CRITICAL_FLAG_CH[3]),
            "warning_ch1": bool(value & WARNING_FLAG_CH[1]),
            "warning_ch2": bool(value & WARNING_FLAG_CH[2]),
            "warning_ch3": bool(value & WARNING_FLAG_CH[3]),
            "sum_alert": bool(value & SUM_ALERT_FLAG),
            "power_alert": bool(value & POWER_ALERT_FLAG),
            "timing_alert": bool(value & TIMING_ALERT_FLAG),
            "conversion_ready": bool(value & CONVERSION_READY_FLAG)
        }


    def clear_alert_flags(self):

        # Reading the mask/enable register does not clear
        # the flags. Reconfigure latching or use the device's
        # alert handling mechanism as appropriate.
        return self.alert_status()


    # ========================================================
    # SHUNT VOLTAGE SUM
    # ========================================================

    def shunt_voltage_sum(self):

        raw = self._read_register(REG_SHUNT_SUM)

        return self._signed_13(raw) * self.SHUNT_LSB


    def set_shunt_sum_limit(self, voltage):

        self._write_shunt_limit(
            REG_SHUNT_SUM_LIMIT,
            voltage
        )


    # ========================================================
    # RAW REGISTER ACCESS
    # ========================================================

    def read_register(self, reg):

        return self._read_register(reg)


    def write_register(self, reg, value):

        if not 0 <= value <= 0xFFFF:
            raise ValueError("Register value must be 16-bit")

        self._write_register(reg, value)
