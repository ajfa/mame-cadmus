// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    Spectra Logic RH70/RM05 style disk controller of the PCS Cadmus.

    Register file (word offsets from 017776700):
      0 CS1  1 WC  2 BA  3 DA  4 CS2  5 DS  6 ER1  7 AS  8 LA  9 DB
      10 MR1 11 DT 12 SN 13 OF 14 DC 15 HR 16 MR2 17 ER2 18 EC1 19 EC2
      20 BAE 21 CS3

    EEPROM (2048 bytes, read with WC = address and function 040):
      1024/1025 'S','W' magic; 0110+drive = parameter block index;
      0320+p sectors per track, 0520+p heads, 0720+p / 01120+p cylinders.

    Data moves as QBUS words, first byte of a sector in the low byte.
    The emulated drive is a Fujitsu M2322 (823 x 10 x 32), the "WD82"
    of the MUNIX partition table.
*/

#include "emu.h"
#include "cadmus_sw.h"

#define VERBOSE (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(CADMUS_SW, cadmus_sw_device, "cadmus_sw", "Spectra Logic disk controller (PCS Cadmus)")

namespace {

enum : u16
{
	CS1_GO   = 0000001,
	CS1_IE   = 0000100,
	CS1_RDY  = 0000200,
	CS1_DVA  = 0004000,
	CS1_TRE  = 0040000,
	CS1_SC   = 0100000,

	CS2_CLR  = 0000040,
	CS2_IR   = 0000100,
	CS2_NEM  = 0004000,
	CS2_NED  = 0010000,

	DS_VV    = 0000100,
	DS_DRY   = 0000200,
	DS_DPR   = 0000400,
	DS_MOL   = 0010000,
	DS_ERR   = 0040000,

	ER1_ILF  = 0000001,
	ER1_IAE  = 0002000
};

enum : u16
{
	F_NOP    = 000,
	F_RECAL  = 006,
	F_DCLR   = 010,
	F_OFFSET = 014,
	F_RTC    = 016,
	F_PRESET = 020,
	F_PACK   = 022,
	F_SEARCH = 030,
	F_RDPROM = 040,
	F_WTPROM = 042,
	F_RSPROM = 044,
	F_WCHK   = 050,
	F_WCOM   = 060,
	F_WHDR   = 062,
	F_FORMAT = 066,
	F_RCOM   = 070,
	F_RHDR   = 072
};

} // anonymous namespace

cadmus_sw_device::cadmus_sw_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, CADMUS_SW, tag, owner, clock)
	, m_qbus(*this, finder_base::DUMMY_TAG)
	, m_hd(*this, "hd%u", 0U)
{
}

void cadmus_sw_device::device_add_mconfig(machine_config &config)
{
	HARDDISK(config, m_hd[0]);
	HARDDISK(config, m_hd[1]);
}

void cadmus_sw_device::eeprom_defaults()
{
	std::fill(std::begin(m_eeprom), std::end(m_eeprom), 0xff);
	m_eeprom[1024] = 'S';
	m_eeprom[1025] = 'W';
	for (int d = 0; d < 2; d++)
		m_eeprom[0110 + d] = 0;
	m_eeprom[0320] = SECTORS;
	m_eeprom[0520] = HEADS;
	m_eeprom[0720] = CYLS & 0xff;
	m_eeprom[01120] = CYLS >> 8;
}

void cadmus_sw_device::device_start()
{
	m_timer = timer_alloc(FUNC(cadmus_sw_device::done), this);
	eeprom_defaults();
	m_qbus->add_card(*this);

	save_item(NAME(m_cs1));
	save_item(NAME(m_wc));
	save_item(NAME(m_ba));
	save_item(NAME(m_da));
	save_item(NAME(m_cs2));
	save_item(NAME(m_er1));
	save_item(NAME(m_as));
	save_item(NAME(m_db));
	save_item(NAME(m_of));
	save_item(NAME(m_dc));
	save_item(NAME(m_er2));
	save_item(NAME(m_bae));
	save_item(NAME(m_cs3));
	save_item(NAME(m_ready));
	save_item(NAME(m_tre));
	save_item(NAME(m_vv));
	save_item(NAME(m_cc));
	save_item(NAME(m_eeprom));
}

void cadmus_sw_device::device_reset()
{
	controller_clear();
	m_vv[0] = m_vv[1] = false;
}

bool cadmus_sw_device::present(int unit) const
{
	return unit < 2 && m_hd[unit]->exists();
}

void cadmus_sw_device::controller_clear()
{
	m_timer->adjust(attotime::never);
	m_cs1 = 0;
	m_wc = m_ba = m_da = 0;
	m_cs2 = 0;
	m_er1 = m_er2 = 0;
	m_as = 0;
	m_bae = 0;
	m_cs3 = 0;
	m_ready = true;
	m_tre = false;
	m_qbus->irq(m_slot, 0254, false);
}

u16 cadmus_sw_device::reg_r(u32 off)
{
	int const unit = m_cs2 & 7;
	switch (off >> 1)
	{
	case 0:
		return (m_cs1 & 0001576) | (m_ready ? CS1_RDY : 0) | CS1_DVA | (m_tre ? (CS1_TRE | CS1_SC) : 0) | ((m_bae & 3) << 8);
	case 1: return m_wc;
	case 2: return m_ba;
	case 3: return m_da;
	case 4: return (m_cs2 & ~(CS2_CLR | CS2_NED)) | CS2_IR | (present(unit) ? 0 : CS2_NED);
	case 5:
		if (!present(unit))
			return 0;
		return DS_MOL | DS_DPR | DS_DRY | (m_vv[unit] ? DS_VV : 0) | ((m_er1 || m_er2) ? DS_ERR : 0);
	case 6: return m_er1;
	case 7: return m_as;
	case 8: return 0;
	case 9: return m_db;
	case 10: return 0;
	case 11: return present(unit) ? 020027 : 0;
	case 12: return 0x0100 + unit;
	case 13: return m_of;
	case 14: return m_dc;
	case 15: return unit < 2 ? m_cc[unit] : 0;
	case 16: return 0;
	case 17: return m_er2;
	case 18: return 0;
	case 19: return 0;
	case 20: return m_bae;
	case 21: return m_cs3;
	}
	return 0;
}

void cadmus_sw_device::reg_w(u32 off, u16 data, u16 mask)
{
	u16 const mem_mask = mask;
	switch (off >> 1)
	{
	case 0:
		if (BIT(mask, 8, 8))
		{
			m_bae = (m_bae & ~3) | ((data >> 8) & 3);
			// writing TRE clears the transfer error
			if (data & CS1_TRE)
				m_tre = false;
		}
		if (BIT(mask, 0, 8))
		{
			m_cs1 = (m_cs1 & ~0177) | (data & 0177);
			if ((data & CS1_GO) && m_ready)
			{
				// a new command starts without the error of the previous one
				m_tre = false;
				m_cs2 &= ~CS2_NED;
				command(data & 076);
			}
		}
		break;
	case 1: COMBINE_DATA(&m_wc); break;
	case 2: COMBINE_DATA(&m_ba); m_ba &= ~1; break;
	case 3: COMBINE_DATA(&m_da); break;
	case 4:
		if (data & CS2_CLR)
			controller_clear();
		else
			COMBINE_DATA(&m_cs2);
		break;
	case 6: COMBINE_DATA(&m_er1); break;
	case 7: m_as &= ~data; break;
	case 9: COMBINE_DATA(&m_db); break;
	case 13: COMBINE_DATA(&m_of); break;
	case 14: COMBINE_DATA(&m_dc); break;
	case 17: COMBINE_DATA(&m_er2); break;
	case 20: COMBINE_DATA(&m_bae); m_bae &= 077; break;
	case 21: COMBINE_DATA(&m_cs3); break;
	default: break;
	}
}

void cadmus_sw_device::command(u16 func)
{
	int const unit = m_cs2 & 7;
	LOG("command %03o unit %d dc %d da %04x wc %04x ba %02x%04x\n", func, unit, m_dc, m_da, m_wc, m_bae, m_ba);

	switch (func)
	{
	case F_RDPROM:
		m_db = m_eeprom[m_wc & 0x7ff];
		finish(false);
		return;
	case F_WTPROM:
		m_eeprom[m_wc & 0x7ff] = m_db & 0xff;
		finish(false);
		return;
	case F_RSPROM:
		eeprom_defaults();
		finish(false);
		return;
	}

	if (!present(unit))
	{
		m_cs2 |= CS2_NED;
		finish(true);
		return;
	}

	switch (func)
	{
	case F_NOP:
		finish(false);
		break;
	case F_DCLR:
		m_er1 = m_er2 = 0;
		m_tre = false;
		finish(false);
		break;
	case F_PRESET:
		m_vv[unit] = true;
		m_da = 0;
		m_dc = 0;
		m_cc[unit] = 0;
		finish(false);
		break;
	case F_PACK:
		m_vv[unit] = true;
		finish(false);
		break;
	case F_RECAL:
		m_cc[unit] = 0;
		finish(false);
		break;
	case F_SEARCH:
		m_cc[unit] = m_dc;
		finish(false);
		break;
	case F_OFFSET:
	case F_RTC:
		finish(false);
		break;
	case F_FORMAT:
		// off-line format of the whole drive: nothing to do on an image
		m_ready = false;
		m_timer->adjust(attotime::from_msec(50), 0);
		break;
	case F_WCHK:
	case F_WCOM:
	case F_WHDR:
	case F_RCOM:
	case F_RHDR:
		transfer(func);
		break;
	default:
		m_er1 |= ER1_ILF;
		finish(true);
		break;
	}
}

void cadmus_sw_device::transfer(u16 func)
{
	int const unit = m_cs2 & 7;
	harddisk_image_device &hd = *m_hd[unit];
	bool const hdr = (func == F_RHDR) || (func == F_WHDR);
	bool const rd = (func == F_RCOM) || (func == F_RHDR);
	bool const wchk = func == F_WCHK;

	u32 words = m_wc ? (0x10000 - m_wc) : 0x10000;
	u32 addr = (u32(m_bae & 077) << 16) | m_ba;
	u32 cyl = m_dc;
	u32 trk = (m_da >> 8) & 0xff;
	u32 sec = m_da & 0xff;
	bool error = false;
	int sectors = 0;
	u8 buf[512];

	while (words)
	{
		if (cyl >= CYLS || trk >= HEADS || sec >= SECTORS)
		{
			m_er1 |= ER1_IAE;
			error = true;
			break;
		}
		u32 const lba = (cyl * HEADS + trk) * SECTORS + sec;

		if (hdr)
		{
			u16 const h[2] = { u16(0150000 | cyl), u16((trk << 8) | sec) };
			for (int i = 0; i < 2 && words; i++, words--, addr += 2)
				if (rd)
					m_qbus->dma_w(addr, h[i]);
		}

		u32 const n = std::min<u32>(words, 256);
		if (rd)
		{
			if (!hd.read(lba, buf))
				std::fill(std::begin(buf), std::end(buf), 0);
			for (u32 i = 0; i < n; i++)
				m_qbus->dma_w(addr + i * 2, buf[i * 2] | (buf[i * 2 + 1] << 8));
		}
		else if (!wchk)
		{
			if (n < 256)
				std::fill(std::begin(buf), std::end(buf), 0);
			for (u32 i = 0; i < n; i++)
			{
				u16 const w = m_qbus->dma_r(addr + i * 2);
				buf[i * 2] = w & 0xff;
				buf[i * 2 + 1] = w >> 8;
			}
			hd.write(lba, buf);
		}
		words -= n;
		addr += n * 2;
		sectors++;

		if (++sec >= SECTORS)
		{
			sec = 0;
			if (++trk >= HEADS)
			{
				trk = 0;
				cyl++;
			}
		}
	}

	m_wc = u16(0x10000 - words);
	m_ba = addr & 0xffff;
	m_bae = (addr >> 16) & 077;
	m_dc = cyl;
	m_da = (trk << 8) | sec;
	m_cc[unit] = cyl;

	LOG("transfer %s %d sectors%s\n", rd ? "read" : "write", sectors, error ? " ERROR" : "");

	if (error)
	{
		finish(true);
		return;
	}
	m_ready = false;
	m_timer->adjust(attotime::from_usec(200 + 25 * sectors), 0);
}

TIMER_CALLBACK_MEMBER(cadmus_sw_device::done)
{
	finish(false);
}

void cadmus_sw_device::finish(bool error)
{
	if (error)
		m_tre = true;
	m_ready = true;
	if (m_cs1 & CS1_IE)
	{
		m_cs1 &= ~CS1_IE;
		m_qbus->irq(m_slot, 0254, true);
	}
}
