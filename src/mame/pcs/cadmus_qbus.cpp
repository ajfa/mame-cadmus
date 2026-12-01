// license:BSD-3-Clause
// copyright-holders:ajfa

#include "emu.h"
#include "cadmus_qbus.h"

DEFINE_DEVICE_TYPE(CADMUS_QBUS, cadmus_qbus_device, "cadmus_qbus", "PCS Cadmus QBUS")

cadmus_qbus_device::cadmus_qbus_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, CADMUS_QBUS, tag, owner, clock)
	, m_irq_cb(*this)
{
	std::fill(std::begin(m_pending), std::end(m_pending), 0);
}

void cadmus_qbus_device::device_start()
{
	save_item(NAME(m_pending));
	save_item(NAME(m_irq_state));
}

void cadmus_qbus_device::device_reset()
{
	std::fill(std::begin(m_pending), std::end(m_pending), 0);
	update_irq();
}

void cadmus_qbus_device::add_card(cadmus_qbus_card &card)
{
	card.attach(this, m_cards.size());
	m_cards.push_back(&card);
}

bool cadmus_qbus_device::io_r(u32 off, u16 &data)
{
	for (auto *c : m_cards)
	{
		if (off >= c->io_base() && off < c->io_base() + c->io_size())
		{
			data = c->reg_r(off - c->io_base());
			return true;
		}
	}
	return false;
}

bool cadmus_qbus_device::io_w(u32 off, u16 data, u16 mask)
{
	for (auto *c : m_cards)
	{
		if (off >= c->io_base() && off < c->io_base() + c->io_size())
		{
			c->reg_w(off - c->io_base(), data, mask);
			return true;
		}
	}
	return false;
}

void cadmus_qbus_device::bus_init()
{
	for (auto *c : m_cards)
		c->bus_init();
}

void cadmus_qbus_device::irq(int slot, u16 vector, bool state)
{
	m_pending[slot] = state ? vector : 0;
	update_irq();
}

u8 cadmus_qbus_device::iack()
{
	// the card nearest the CPU (lowest slot) wins; the request is dropped on acknowledge
	for (int i = 0; i < 8; i++)
	{
		if (m_pending[i])
		{
			u16 const v = m_pending[i];
			if (!machine().side_effects_disabled())
			{
				m_pending[i] = 0;
				update_irq();
			}
			return v & 0xff;
		}
	}
	return 0x18; // spurious
}

void cadmus_qbus_device::update_irq()
{
	bool st = false;
	for (u16 p : m_pending)
		if (p)
			st = true;
	if (st != m_irq_state)
	{
		m_irq_state = st;
		m_irq_cb(st ? 1 : 0);
	}
}
