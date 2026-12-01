// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    PCS Cadmus (68020, MINITOR-32 monitor), running MUNIX V.3/32

    Reconstructed from the MINITOR source and the MUNIX 1.2 kernel sources
    rebuilt by Holger Veit (github.com/hveit01/pcs-munix).

    Logical address map (68020 addresses, 30 significant bits):
      00000000-3f7fffff  user space: PTBR holds one 16-bit descriptor per 1 MB
                         segment (0xc000 = valid, low 14 bits = page table
                         address in 1 KB units); page tables hold 256 PTEs
      3f800000-3fefffff  system space: SPT entry per 4 KB page
      3ff80000-3ff8ffff  MINITOR ROM
      3ffc0000-3ffc07ff  PTBR
      3ffc8000-3ffc9fff  PTE cache (translation buffer; not needed here)
      3ffca000-3ffcbfff  SPT
      3ffd0000-3ffd0fff  DMA page table (QBUS 22-bit address -> physical)
      3ffd8000-3ffd8fff  LRU bits per physical page (hardware maintained)
      3ffd9000-3ffd9fff  page usage counters (a write decrements)
      3ffe0000-3ffe003f  MC68901 MFP (odd bytes): console and clock chip port
      3ffe8000           PCR  processor control
      3ffe8002           ESR  error status (read clears)
      3ffe8004           PBC  memory/cache configuration
      3ffe8006           CCR  cache control
      3fffe000-3fffffff  QBUS I/O page

    PTE: V(31) prot(30-28) offboard(27) cw(25) lock(24) pfn(11-0)
    prot bits: 4 = user, 2 = write, 1 = read

    Interrupts: line clock autovector level 3 (PCR bit 2), QBUS devices
    vectored at level 4, MFP vectored at level 5; QBUS and MFP requests
    reach the CPU only while PCR bit 3 is set.
*/

#include "emu.h"

#include "cadmus_qbus.h"
#include "cadmus_sw.h"
#include "cadmus_ts.h"

#include "bus/rs232/rs232.h"
#include "cpu/m68000/m68020.h"
#include "machine/mc68901.h"
#include "machine/ram.h"

#define LOG_MMU     (1U << 1)
#define LOG_REGS    (1U << 2)
#define LOG_BERR    (1U << 3)

#define VERBOSE (LOG_GENERAL)
#include "logmacro.h"

namespace {

static constexpr u32 SYSVA = 0x3f800000;
static constexpr u32 HWBASE = 0x3ff00000;

enum : u16
{
	ESR_NOT_VALID   = 0x0001,
	ESR_NOT_EXEC    = 0x0002,
	ESR_NOT_WRITE   = 0x0004,
	ESR_INVALID     = 0x0008,
	ESR_NOT_USER    = 0x0010,
	ESR_MEGAPAGE    = 0x0020,
	ESR_TIMEOUT     = 0x0040
};

class cadmus_state : public driver_device
{
public:
	cadmus_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_ram(*this, RAM_TAG)
		, m_mfp(*this, "mfp")
		, m_rs232(*this, "rs232")
		, m_qbus(*this, "qbus")
		, m_rom(*this, "minitor")
	{
	}

	void cadmus(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<m68020fpu_device> m_maincpu;
	required_device<ram_device> m_ram;
	required_device<mc68901_device> m_mfp;
	required_device<rs232_port_device> m_rs232;
	required_device<cadmus_qbus_device> m_qbus;
	required_region_ptr<u32> m_rom;

	void mem_map(address_map &map) ATTR_COLD;
	void cpu_space_map(address_map &map) ATTR_COLD;

	u32 bus_r(offs_t offset, u32 mem_mask);
	void bus_w(offs_t offset, u32 data, u32 mem_mask);

	bool translate(u32 va, bool write, bool user, u32 &pa, bool &offboard);
	void fault(u32 va, bool write, u16 esr);

	u32 phys_r(u32 va, u32 pa, bool offboard, u32 mem_mask);
	void phys_w(u32 va, u32 pa, bool offboard, u32 data, u32 mem_mask);

	u32 hw_r(u32 va, u32 mem_mask);
	void hw_w(u32 va, u32 data, u32 mem_mask);
	u16 hw16_r(u32 a, u16 mask);
	void hw16_w(u32 a, u16 data, u16 mask);

	// QBUS DMA through the DMA page table
	u16 dma_r(u32 qaddr);
	void dma_w(u32 qaddr, u16 data);

	void qbus_irq(int state);
	void reset_instr(int state);
	void update_irqs();
	void mfp_irq(int state);
	void rtc_gpio_w(u8 data);
	u8 rtc_read(int reg);

	TIMER_CALLBACK_MEMBER(line_clock);

	u32 *m_ramptr = nullptr;
	u32 m_ramsize = 0;

	u16 m_ptbr[1024];
	u32 m_ptec[2048];
	u32 m_spt[2048];
	u32 m_dmapt[1024];
	u8 m_lru[4096];

	u16 m_pcr = 0;
	u16 m_esr = 0;
	u16 m_pbc = 0;
	u16 m_ccr = 0;

	bool m_boot = true;
	bool m_clk_irq = false;
	bool m_qbus_irq = false;
	bool m_mfp_irq = false;
	emu_timer *m_clock_timer = nullptr;

	u8 m_rtc_addr = 0;
	u8 m_rtc_gpio = 0x7f;
};

void cadmus_state::machine_start()
{
	m_ramptr = reinterpret_cast<u32 *>(m_ram->pointer());
	m_ramsize = m_ram->size();

	m_clock_timer = timer_alloc(FUNC(cadmus_state::line_clock), this);

	// must follow the CPU's own start, which clears it
	m_maincpu->set_emmu_enable(true);

	std::fill(std::begin(m_ptbr), std::end(m_ptbr), 0);
	std::fill(std::begin(m_ptec), std::end(m_ptec), 0);
	std::fill(std::begin(m_spt), std::end(m_spt), 0);
	std::fill(std::begin(m_dmapt), std::end(m_dmapt), 0);
	std::fill(std::begin(m_lru), std::end(m_lru), 0);

	save_item(NAME(m_ptbr));
	save_item(NAME(m_ptec));
	save_item(NAME(m_spt));
	save_item(NAME(m_dmapt));
	save_item(NAME(m_lru));
	save_item(NAME(m_pcr));
	save_item(NAME(m_esr));
	save_item(NAME(m_pbc));
	save_item(NAME(m_ccr));
	save_item(NAME(m_boot));
	save_item(NAME(m_clk_irq));
	save_item(NAME(m_qbus_irq));
	save_item(NAME(m_mfp_irq));
	save_item(NAME(m_rtc_addr));
	save_item(NAME(m_rtc_gpio));

	m_qbus->set_dma_callbacks(
			[this] (u32 a) { return dma_r(a); },
			[this] (u32 a, u16 d) { dma_w(a, d); });
}

void cadmus_state::machine_reset()
{
	m_boot = true;
	m_pcr = 0;
	m_esr = 0;
	m_ccr = 0;
	m_clk_irq = false;
	m_maincpu->set_input_line(M68K_IRQ_3, CLEAR_LINE);
	update_irqs();
	m_clock_timer->adjust(attotime::from_hz(50), 0, attotime::from_hz(50));

	// clock chip ready line (GPIP7) is always high
	m_mfp->i7_w(1);
}

TIMER_CALLBACK_MEMBER(cadmus_state::line_clock)
{
	if (BIT(m_pcr, 2) && !m_clk_irq)
	{
		m_clk_irq = true;
		m_maincpu->set_input_line(M68K_IRQ_3, ASSERT_LINE);
	}
}

// the RESET instruction resets the peripherals: MFP and QBUS (BINIT)
void cadmus_state::reset_instr(int state)
{
	if (!state)
		return;
	m_mfp->reset();
	m_qbus->bus_init();
	m_qbus->reset();
	m_mfp->i7_w(1);
}

// PCR bit 3 gates the external interrupts: the kernel sets it (PCR |= 0x29),
// MINITOR clears it (PCR = 0x21) and works by polling
void cadmus_state::update_irqs()
{
	bool const en = BIT(m_pcr, 3);
	m_maincpu->set_input_line(M68K_IRQ_4, (en && m_qbus_irq) ? ASSERT_LINE : CLEAR_LINE);
	m_maincpu->set_input_line(M68K_IRQ_5, (en && m_mfp_irq) ? ASSERT_LINE : CLEAR_LINE);
}

void cadmus_state::qbus_irq(int state)
{
	m_qbus_irq = state;
	update_irqs();
}

void cadmus_state::mfp_irq(int state)
{
	m_mfp_irq = state;
	update_irqs();
}

void cadmus_state::fault(u32 va, bool write, u16 esr)
{
	if (machine().side_effects_disabled())
		return;

	LOGMASKED(LOG_BERR, "bus error va %08x %s esr %04x fc %d pc %08x\n", va, write ? "w" : "r", esr, m_maincpu->get_fc(), m_maincpu->pc());
	m_esr = esr;
	m_maincpu->set_buserror_details(va, write ? 0 : 1, m_maincpu->get_fc(), true);
}

bool cadmus_state::translate(u32 va, bool write, bool user, u32 &pa, bool &offboard)
{
	u32 pte;

	if (va >= SYSVA)
	{
		if (user)
		{
			fault(va, write, ESR_NOT_USER);
			return false;
		}
		pte = m_spt[(va - SYSVA) >> 12];
	}
	else
	{
		u16 const seg = m_ptbr[va >> 20];
		if ((seg & 0xc000) != 0xc000)
		{
			fault(va, write, ESR_MEGAPAGE);
			return false;
		}
		u32 const ptpa = (u32(seg & 0x3fff) << 10) + (((va >> 12) & 0xff) << 2);
		if (ptpa >= m_ramsize)
		{
			fault(va, write, ESR_TIMEOUT);
			return false;
		}
		pte = m_ramptr[ptpa >> 2];
	}

	if (!BIT(pte, 31))
	{
		fault(va, write, ESR_NOT_VALID);
		return false;
	}

	u8 const prot = (pte >> 28) & 7;
	if (user && !BIT(prot, 2))
	{
		fault(va, write, ESR_NOT_USER);
		return false;
	}
	if (write && !BIT(prot, 1))
	{
		fault(va, write, ESR_NOT_WRITE);
		return false;
	}
	if (!prot)
	{
		fault(va, write, ESR_NOT_VALID);
		return false;
	}

	u32 const pfn = pte & 0xfff;
	pa = (pfn << 12) | (va & 0xfff);
	offboard = BIT(pte, 27);

	if (!machine().side_effects_disabled())
		m_lru[pfn] |= write ? 0x87 : 0x83;

	return true;
}

u32 cadmus_state::phys_r(u32 va, u32 pa, bool offboard, u32 mem_mask)
{
	if (!offboard && pa < m_ramsize)
	{
		if (BIT(m_pcr, 6))
		{
			// memory boards answer with their size class when read through the QBUS path
			u32 const mb = m_ramsize >> 20;
			u32 const code = (mb > 12) ? 8 : (mb > 8) ? 4 : (mb > 4) ? 2 : 1;
			return 0xfff0fff0 | (code << 16) | code;
		}
		return m_ramptr[pa >> 2];
	}

	if (BIT(m_pcr, 6) && !offboard)
		return 0xffffffff;

	fault(va, false, ESR_TIMEOUT);
	return 0xffffffff;
}

void cadmus_state::phys_w(u32 va, u32 pa, bool offboard, u32 data, u32 mem_mask)
{
	if (!offboard && pa < m_ramsize)
	{
		COMBINE_DATA(&m_ramptr[pa >> 2]);
		return;
	}

	fault(va, true, ESR_TIMEOUT);
}

u32 cadmus_state::bus_r(offs_t offset, u32 mem_mask)
{
	u32 const va = offset << 2;

	if (m_boot && va < 0x10000)
		return m_rom[offset & 0x3fff];

	if (va >= 0x40000000)
	{
		fault(va, false, ESR_INVALID);
		return 0xffffffff;
	}

	bool const user = !BIT(m_maincpu->get_fc(), 2);

	if (va >= HWBASE)
	{
		if (user && !machine().side_effects_disabled())
		{
			fault(va, false, ESR_NOT_USER);
			return 0xffffffff;
		}
		return hw_r(va, mem_mask);
	}

	u32 pa;
	bool offboard;
	if (!translate(va, false, user, pa, offboard))
		return 0xffffffff;

	return phys_r(va, pa, offboard, mem_mask);
}

void cadmus_state::bus_w(offs_t offset, u32 data, u32 mem_mask)
{
	u32 const va = offset << 2;

	if (va >= 0x40000000)
	{
		fault(va, true, ESR_INVALID);
		return;
	}

	bool const user = !BIT(m_maincpu->get_fc(), 2);

	if (va >= HWBASE)
	{
		if (user)
		{
			fault(va, true, ESR_NOT_USER);
			return;
		}
		hw_w(va, data, mem_mask);
		return;
	}

	u32 pa;
	bool offboard;
	if (!translate(va, true, user, pa, offboard))
		return;

	phys_w(va, pa, offboard, data, mem_mask);
}

u32 cadmus_state::hw_r(u32 va, u32 mem_mask)
{
	if (!machine().side_effects_disabled())
		m_boot = false;

	// whole-word structures first
	if (va >= 0x3ff80000 && va < 0x3ff90000)
		return m_rom[(va & 0xffff) >> 2];
	if (va >= 0x3ffc8000 && va < 0x3ffca000)
		return m_ptec[(va & 0x1fff) >> 2];
	if (va >= 0x3ffca000 && va < 0x3ffcc000)
		return m_spt[(va - 0x3ffca000) >> 2];
	if (va >= 0x3ffd0000 && va < 0x3ffd1000)
		return m_dmapt[(va & 0xfff) >> 2];

	u32 r = 0;
	if (ACCESSING_BITS_16_31)
		r |= u32(hw16_r(va, mem_mask >> 16)) << 16;
	if (ACCESSING_BITS_0_15)
		r |= hw16_r(va + 2, mem_mask & 0xffff);
	return r;
}

void cadmus_state::hw_w(u32 va, u32 data, u32 mem_mask)
{
	m_boot = false;

	if (va >= 0x3ffc8000 && va < 0x3ffca000)
	{
		COMBINE_DATA(&m_ptec[(va & 0x1fff) >> 2]);
		return;
	}
	if (va >= 0x3ffca000 && va < 0x3ffcc000)
	{
		COMBINE_DATA(&m_spt[(va - 0x3ffca000) >> 2]);
		return;
	}
	if (va >= 0x3ffd0000 && va < 0x3ffd1000)
	{
		COMBINE_DATA(&m_dmapt[(va & 0xfff) >> 2]);
		return;
	}

	if (ACCESSING_BITS_16_31)
		hw16_w(va, data >> 16, mem_mask >> 16);
	if (ACCESSING_BITS_0_15)
		hw16_w(va + 2, data & 0xffff, mem_mask & 0xffff);
}

u16 cadmus_state::hw16_r(u32 a, u16 mask)
{
	if (a >= 0x3ffc0000 && a < 0x3ffc0800)
		return m_ptbr[(a & 0x7ff) >> 1];

	if (a >= 0x3ffd8000 && a < 0x3ffda000)
	{
		// LRU bytes, and page usage counters which read back the same bits
		u32 const i = a & 0xffe;
		return (u16(m_lru[i]) << 8) | m_lru[i + 1];
	}

	if (a >= 0x3ffe0000 && a < 0x3ffe0040)
		return 0xff00 | (BIT(mask, 0, 8) ? m_mfp->read((a & 0x3f) >> 1) : 0xff);

	switch (a)
	{
	case 0x3ffe8000:
		return m_pcr;
	case 0x3ffe8002:
		{
			u16 const r = m_esr;
			if (!machine().side_effects_disabled())
				m_esr = 0;
			return r;
		}
	case 0x3ffe8004:
		return m_pbc;
	case 0x3ffe8006:
		return m_ccr;
	}

	if (a >= 0x3fffe000)
	{
		u16 data;
		if (m_qbus->io_r(a & 0x1fff, data))
			return data;
	}

	if (!machine().side_effects_disabled())
		LOGMASKED(LOG_BERR, "no device at %08x pc %08x\n", a, m_maincpu->pc());
	fault(a, false, ESR_TIMEOUT);
	return 0xffff;
}

void cadmus_state::hw16_w(u32 a, u16 data, u16 mem_mask)
{
	u16 const mask = mem_mask;
	if (a >= 0x3ffc0000 && a < 0x3ffc0800)
	{
		COMBINE_DATA(&m_ptbr[(a & 0x7ff) >> 1]);
		return;
	}

	if (a >= 0x3ffd8000 && a < 0x3ffd9000)
	{
		u32 const i = a & 0xffe;
		if (BIT(mask, 8, 8))
			m_lru[i] = data >> 8;
		if (BIT(mask, 0, 8))
			m_lru[i + 1] = data & 0xff;
		return;
	}
	if (a >= 0x3ffd9000 && a < 0x3ffda000)
	{
		// a write decrements the two-bit reference counter of the page
		u32 const i = a & 0xffe;
		for (int b = 0; b < 2; b++)
		{
			if (!BIT(mask, b ? 0 : 8, 8))
				continue;
			u8 &l = m_lru[i + b];
			u8 cnt = l & 3;
			if (cnt)
				cnt--;
			l = (l & ~0x83) | cnt | (cnt ? 0x80 : 0);
		}
		return;
	}

	if (a >= 0x3ffe0000 && a < 0x3ffe0040)
	{
		if (BIT(mask, 0, 8))
			m_mfp->write((a & 0x3f) >> 1, data & 0xff);
		return;
	}

	switch (a)
	{
	case 0x3ffe8000:
		LOGMASKED(LOG_REGS, "PCR %04x pc %08x\n", data, m_maincpu->pc());
		if (BIT(data, 1) && !BIT(m_pcr, 1))
			m_qbus->bus_init();
		COMBINE_DATA(&m_pcr);
		update_irqs();
		return;
	case 0x3ffe8002:
		m_esr = 0;
		return;
	case 0x3ffe8004:
		LOGMASKED(LOG_REGS, "PBC %04x\n", data);
		COMBINE_DATA(&m_pbc);
		return;
	case 0x3ffe8006:
		COMBINE_DATA(&m_ccr);
		return;
	}

	if (a >= 0x3fffe000)
	{
		if (m_qbus->io_w(a & 0x1fff, data, mask))
			return;
	}

	LOGMASKED(LOG_BERR, "no device at %08x (write %04x) pc %08x\n", a, data, m_maincpu->pc());
	fault(a, true, ESR_TIMEOUT);
}

u16 cadmus_state::dma_r(u32 qaddr)
{
	u32 const pte = m_dmapt[(qaddr >> 12) & 0x3ff];
	u32 const pa = ((pte & 0xfff) << 12) | (qaddr & 0xffe);
	if (!BIT(pte, 31) || pa >= m_ramsize)
	{
		logerror("DMA read fault qaddr %06x pte %08x\n", qaddr, pte);
		return 0;
	}
	m_lru[pte & 0xfff] |= 0x83;
	u32 const w = m_ramptr[pa >> 2];
	return BIT(pa, 1) ? (w & 0xffff) : (w >> 16);
}

void cadmus_state::dma_w(u32 qaddr, u16 data)
{
	u32 const pte = m_dmapt[(qaddr >> 12) & 0x3ff];
	u32 const pa = ((pte & 0xfff) << 12) | (qaddr & 0xffe);
	if (!BIT(pte, 31) || pa >= m_ramsize)
	{
		logerror("DMA write fault qaddr %06x pte %08x\n", qaddr, pte);
		return;
	}
	m_lru[pte & 0xfff] |= 0x87;
	u32 &w = m_ramptr[pa >> 2];
	if (BIT(pa, 1))
		w = (w & 0xffff0000) | data;
	else
		w = (w & 0x0000ffff) | (u32(data) << 16);
}

// Clock chip (MSM5832 style, 4-bit) on the MFP general purpose port:
// bits 0-3 data, 4 /READ, 5 /WRITE, 6 /ADDRESS, 7 READY (input)
void cadmus_state::rtc_gpio_w(u8 data)
{
	u8 const prev = m_rtc_gpio;
	m_rtc_gpio = data;

	if (!BIT(data, 6))
		m_rtc_addr = data & 0x0f;

	if (!BIT(data, 4))
	{
		u8 const v = rtc_read(m_rtc_addr);
		m_mfp->i0_w(BIT(v, 0));
		m_mfp->i1_w(BIT(v, 1));
		m_mfp->i2_w(BIT(v, 2));
		m_mfp->i3_w(BIT(v, 3));
	}

	if (!BIT(data, 5) && BIT(prev, 5))
		LOGMASKED(LOG_REGS, "clock chip write reg %d = %d (ignored)\n", m_rtc_addr, data & 0x0f);
}

u8 cadmus_state::rtc_read(int reg)
{
	// MUNIX takes the chip as UTC and applies its own time zone (MEZ)
	system_time t;
	machine().current_datetime(t);
	auto const &lt = t.utc_time;

	// MUNIX keeps two-digit years from 1970; show a year of the same
	// calendar (28-year cycle) inside its range
	int year = lt.year;
	while (year >= 2000)
		year -= 28;
	year %= 100;

	switch (reg)
	{
	case 0:  return lt.second % 10;
	case 1:  return lt.second / 10;
	case 2:  return lt.minute % 10;
	case 3:  return lt.minute / 10;
	case 4:  return lt.hour % 10;
	case 5:  return 8 | (lt.hour / 10);
	case 6:  return lt.weekday;
	case 7:  return lt.mday % 10;
	case 8:  return lt.mday / 10;
	case 9:  return (lt.month + 1) % 10;
	case 10: return (lt.month + 1) / 10;
	case 11: return year % 10;
	case 12: return year / 10;
	default: return 0;
	}
}

void cadmus_state::mem_map(address_map &map)
{
	map(0x00000000, 0xffffffff).rw(FUNC(cadmus_state::bus_r), FUNC(cadmus_state::bus_w));
}

void cadmus_state::cpu_space_map(address_map &map)
{
	map(0xfffffff0, 0xffffffff).m(m_maincpu, FUNC(m68020fpu_device::autovectors_map));
	map(0xfffffff7, 0xfffffff7).lr8(NAME([this] () -> u8
	{
		if (!machine().side_effects_disabled())
		{
			m_clk_irq = false;
			m_maincpu->set_input_line(M68K_IRQ_3, CLEAR_LINE);
		}
		return 0x1b;
	}));
	map(0xfffffff9, 0xfffffff9).lr8(NAME([this] () -> u8 { return m_qbus->iack(); }));
	map(0xfffffffb, 0xfffffffb).lr8(NAME([this] () -> u8 { return m_mfp->get_vector(); }));
}

static DEVICE_INPUT_DEFAULTS_START(terminal)
	DEVICE_INPUT_DEFAULTS("RS232_RXBAUD", 0xff, RS232_BAUD_9600)
	DEVICE_INPUT_DEFAULTS("RS232_TXBAUD", 0xff, RS232_BAUD_9600)
	DEVICE_INPUT_DEFAULTS("RS232_DATABITS", 0xff, RS232_DATABITS_8)
	DEVICE_INPUT_DEFAULTS("RS232_PARITY", 0xff, RS232_PARITY_NONE)
	DEVICE_INPUT_DEFAULTS("RS232_STOPBITS", 0xff, RS232_STOPBITS_1)
DEVICE_INPUT_DEFAULTS_END

void cadmus_state::cadmus(machine_config &config)
{
	M68020FPU(config, m_maincpu, 16_MHz_XTAL);
	m_maincpu->set_addrmap(AS_PROGRAM, &cadmus_state::mem_map);
	m_maincpu->set_addrmap(m68000_base_device::AS_CPU_SPACE, &cadmus_state::cpu_space_map);
	m_maincpu->reset_cb().set(FUNC(cadmus_state::reset_instr));

	RAM(config, m_ram);
	m_ram->set_default_size("8M");
	m_ram->set_extra_options("4M,12M");

	MC68901(config, m_mfp, 3.6864_MHz_XTAL);
	m_mfp->set_timer_clock(3.6864_MHz_XTAL);
	m_mfp->out_irq_cb().set(FUNC(cadmus_state::mfp_irq));
	m_mfp->out_tdo_cb().set(m_mfp, FUNC(mc68901_device::tc_w));
	m_mfp->out_tdo_cb().append(m_mfp, FUNC(mc68901_device::rc_w));
	m_mfp->out_so_cb().set(m_rs232, FUNC(rs232_port_device::write_txd));
	m_mfp->out_gpio_cb().set(FUNC(cadmus_state::rtc_gpio_w));

	RS232_PORT(config, m_rs232, default_rs232_devices, "terminal");
	m_rs232->rxd_handler().set(m_mfp, FUNC(mc68901_device::si_w));
	m_rs232->set_option_device_input_defaults("terminal", DEVICE_INPUT_DEFAULTS_NAME(terminal));
	m_rs232->set_option_device_input_defaults("null_modem", DEVICE_INPUT_DEFAULTS_NAME(terminal));
	m_rs232->set_option_device_input_defaults("pty", DEVICE_INPUT_DEFAULTS_NAME(terminal));

	CADMUS_QBUS(config, m_qbus, 0);
	m_qbus->irq_cb().set(FUNC(cadmus_state::qbus_irq));

	// order is QBUS priority: the disk is nearer to the CPU than the tape
	CADMUS_SW(config, "sw").set_bus(m_qbus);
	CADMUS_TS(config, "ts").set_bus(m_qbus);
}

static INPUT_PORTS_START(cadmus)
INPUT_PORTS_END

ROM_START(cadmus)
	ROM_REGION32_BE(0x10000, "minitor", 0)
	ROM_LOAD("minitor_r900-323.bin", 0x0000, 0x10000, CRC(96ad4ec6) SHA1(f53bd1797131abb012f20cb59ae75f2e85d581c0))
ROM_END

} // anonymous namespace

//    YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY  FULLNAME                         FLAGS
COMP( 1988, cadmus, 0,      0,      cadmus,  cadmus, cadmus_state, empty_init, "PCS",   "Cadmus (68020, MINITOR-32)",    MACHINE_NO_SOUND_HW | MACHINE_SUPPORTS_SAVE )
