// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    DEC TS11 compatible tape subsystem on the PCS Cadmus QBUS.

    Registers: TSDB (017772520) takes the command packet address (bits 15-2,
    A17-A16 in bits 1-0); TSSR (017772522) is the status register, a write
    to it initialises the subsystem.

    Commands complete immediately; the message buffer is written and, if the
    packet asked for it, vector 0224 is requested.

    The distribution came on a streaming cartridge, where a read of any size
    returns that many bytes. To keep that, a read here joins successive
    records of the image until the byte count is met or a tape mark is
    reached, and keeps the unread part of the last record for the next
    read (a real TS11 stops at the end of each record).

    Data bytes travel as QBUS words with the first tape byte in the low
    byte, which is why raw dumps of PCS tapes look byte-swapped.
*/

#include "emu.h"
#include "cadmus_ts.h"

#define VERBOSE (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(CADMUS_TS, cadmus_ts_device, "cadmus_ts", "TS11 tape subsystem (PCS Cadmus)")

namespace {

enum : u16
{
	SR_SC   = 0100000,
	SR_NBA  = 0002000,
	SR_SSR  = 0000200,
	SR_OFL  = 0000100,

	X0_TMK  = 0100000,
	X0_RLS  = 0040000,
	X0_RLL  = 0010000,
	X0_WLE  = 0004000,
	X0_ILC  = 0001000,
	X0_ONL  = 0000100,
	X0_WLK  = 0000004,
	X0_BOT  = 0000002
};

} // anonymous namespace

cadmus_ts_device::cadmus_ts_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, CADMUS_TS, tag, owner, clock)
	, m_qbus(*this, finder_base::DUMMY_TAG)
	, m_tape(*this, "tape")
{
}

void cadmus_ts_device::device_add_mconfig(machine_config &config)
{
	SIMH_TAPE_IMAGE(config, m_tape);
}

void cadmus_ts_device::device_start()
{
	m_buf.resize(0x10000 + 0x10000);
	m_qbus->add_card(*this);

	save_item(NAME(m_tssr));
	save_item(NAME(m_xst0));
	save_item(NAME(m_msgbuf));
	save_item(NAME(m_msglen));
	save_item(NAME(m_have_chr));
	save_item(NAME(m_ie));
}

void cadmus_ts_device::device_reset()
{
	subsystem_init();
}

simh_tape_file *cadmus_ts_device::tape() const
{
	return m_tape->exists() ? m_tape->get_file() : nullptr;
}

void cadmus_ts_device::subsystem_init()
{
	m_left.clear();
	m_have_chr = false;
	m_ie = false;
	m_xst0 = 0;
	m_tssr = SR_SSR | SR_NBA | (tape() ? 0 : SR_OFL);
	m_qbus->irq(m_slot, 0224, false);
}

u16 cadmus_ts_device::reg_r(u32 off)
{
	if (off >> 1)
		return (m_tssr & ~SR_OFL) | (tape() ? 0 : SR_OFL);
	return 0;
}

void cadmus_ts_device::reg_w(u32 off, u16 data, u16 mask)
{
	if (off >> 1)
	{
		subsystem_init();
		return;
	}
	command((data & 0xfffc) | (u32(data & 3) << 16));
}

void cadmus_ts_device::command(u32 pkt)
{
	u16 const cmd = m_qbus->dma_r(pkt);
	u16 const w1 = m_qbus->dma_r(pkt + 2);
	u16 const w2 = m_qbus->dma_r(pkt + 4);
	u16 const w3 = m_qbus->dma_r(pkt + 6);
	u32 const addr = w1 | (u32(w2 & 077) << 16);
	u16 const code = cmd & 037;
	u16 const mode = (cmd >> 8) & 017;

	m_ie = BIT(cmd, 7);
	m_qbus->irq(m_slot, 0224, false);

	if (code != 001 && code != 017 && code != 004)
		m_left.clear();

	LOG("cmd %06o (%02o mode %o) w1 %06o w2 %06o w3 %06o\n", cmd, code, mode, w1, w2, w3);

	simh_tape_file *const t = tape();
	m_xst0 = t ? X0_ONL : 0;
	if (t && t->is_read_only())
		m_xst0 |= X0_WLK;

	if (code == 004)
	{
		u16 const lo = m_qbus->dma_r(addr);
		u16 const hi = m_qbus->dma_r(addr + 2);
		m_msglen = m_qbus->dma_r(addr + 4);
		m_msgbuf = lo | (u32(hi & 077) << 16);
		m_have_chr = true;
		message(0, 0);
		return;
	}

	if (!m_have_chr)
	{
		m_tssr = SR_SSR | SR_NBA | SR_SC | (3 << 1);
		if (m_ie)
			m_qbus->irq(m_slot, 0224, true);
		return;
	}

	if (code == 017)
	{
		message(0, 0);
		return;
	}

	if (!t)
	{
		message(3, 0);
		return;
	}

	try
	{
		switch (code)
		{
		case 001: // read
			{
				if (mode == 1)
				{
					m_left.clear();
					t->space_blocks_reverse(1);
				}
				u32 const count = w3 ? w3 : 0x10000;
				u32 got = 0;
				bool tmk = false;
				bool eod = false;
				if (!m_left.empty())
				{
					got = std::min<u32>(m_left.size(), count);
					std::copy_n(m_left.begin(), got, m_buf.begin());
					m_left.erase(m_left.begin(), m_left.begin() + got);
				}
				while (got < count)
				{
					auto const [st, len] = t->read_block(&m_buf[got], m_buf.size() - got);
					if (st == tape_status::FILEMARK || st == tape_status::FILEMARK_EW)
					{
						if (got)
							t->space_filemarks_reverse(1);
						else
							tmk = true;
						break;
					}
					if (st != tape_status::OK && st != tape_status::EW)
					{
						eod = true;
						break;
					}
					got += len;
				}
				u32 const n = std::min(got, count);
				for (u32 i = 0; i < n; i += 2)
					m_qbus->dma_w(addr + i, m_buf[i] | ((i + 1 < n ? m_buf[i + 1] : 0) << 8));
				LOG("read %u of %u%s%s\n", n, count, tmk ? " TMK" : "", eod ? " EOD" : "");
				if (tmk || (eod && !got))
				{
					m_xst0 |= X0_TMK;
					message(2, count);
				}
				else if (got < count)
				{
					m_xst0 |= X0_RLS;
					message(2, count - got);
				}
				else
				{
					// streaming: keep what the read did not take for the next one
					if (got > count)
						m_left.assign(m_buf.begin() + count, m_buf.begin() + got);
					message(0, 0);
				}
			}
			break;

		case 005: // write
			{
				if (t->is_read_only())
				{
					m_xst0 |= X0_WLE;
					message(3, w3);
					break;
				}
				if (mode == 2)
					t->space_blocks_reverse(1);
				u32 const count = w3 ? w3 : 0x10000;
				for (u32 i = 0; i < count; i += 2)
				{
					u16 const w = m_qbus->dma_r(addr + i);
					m_buf[i] = w & 0xff;
					m_buf[i + 1] = w >> 8;
				}
				t->write_block(&m_buf[0], count);
				message(0, 0);
			}
			break;

		case 010: // position
			{
				u32 const count = w1 ? w1 : 0x10000;
				switch (mode)
				{
				case 0:
					{
						auto const [st, n] = t->space_blocks(count);
						if (st == tape_status::FILEMARK || st == tape_status::FILEMARK_EW)
						{
							m_xst0 |= X0_TMK;
							message(2, count - n);
						}
						else
							message(0, 0);
					}
					break;
				case 1:
					{
						auto const [st, n] = t->space_blocks_reverse(count);
						if (st == tape_status::FILEMARK || st == tape_status::FILEMARK_EW)
						{
							m_xst0 |= X0_TMK;
							message(2, count - n);
						}
						else if (st == tape_status::BOM)
						{
							m_xst0 |= X0_BOT;
							message(2, count - n);
						}
						else
							message(0, 0);
					}
					break;
				case 2:
					{
						auto const [st, n] = t->space_filemarks(count);
						message(n == count ? 0 : 2, count - n);
					}
					break;
				case 3:
					{
						auto const [st, n] = t->space_filemarks_reverse(count);
						if (st == tape_status::BOM)
							m_xst0 |= X0_BOT;
						message(n == count ? 0 : 2, count - n);
					}
					break;
				case 4:
					t->rewind(false);
					m_xst0 |= X0_BOT;
					message(0, 0);
					break;
				default:
					m_xst0 |= X0_ILC;
					message(3, 0);
					break;
				}
			}
			break;

		case 011: // format
			if (t->is_read_only())
			{
				m_xst0 |= X0_WLE;
				message(3, 0);
				break;
			}
			if (mode == 0 || mode == 2)
				t->write_filemarks(1);
			message(0, 0);
			break;

		case 012: // drive control: 1 = rewind and unload, 4 = rewind
			if (mode == 1 || mode == 4)
			{
				t->rewind(false);
				m_xst0 |= X0_BOT;
			}
			message(0, 0);
			break;

		case 013: // initialise: no tape motion (MUNIX issues it on every open, also of the no-rewind device)
			message(0, 0);
			break;

		default:
			m_xst0 |= X0_ILC;
			message(3, 0);
			break;
		}
	}
	catch (std::exception const &e)
	{
		logerror("tape image error: %s\n", e.what());
		message(6, 0);
	}
}

void cadmus_ts_device::message(u16 tc, u16 rbpcr)
{
	simh_tape_file *const t = tape();
	if (t && t->read_position().first == tape_status::BOM)
		m_xst0 |= X0_BOT;

	if (m_have_chr)
	{
		u16 const msg[7] = { u16(0x8000 | (tc ? 0x0012 : 0x0010)), 10, rbpcr, m_xst0, 0, 0, 0 };
		u32 const n = std::max<u32>(m_msglen / 2, 7);
		for (u32 i = 0; i < std::min<u32>(n, 7); i++)
			m_qbus->dma_w(m_msgbuf + i * 2, msg[i]);
	}

	m_tssr = SR_SSR | (tc << 1) | (tc ? SR_SC : 0) | (t ? 0 : SR_OFL) | (m_have_chr ? 0 : SR_NBA);
	LOG("done tc %d rbpcr %u xst0 %06o\n", tc, rbpcr, m_xst0);

	if (m_ie)
		m_qbus->irq(m_slot, 0224, true);
}
