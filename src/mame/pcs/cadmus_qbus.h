// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    QBUS side of the PCS Cadmus: I/O page dispatch, vectored interrupts
    and DMA through the CPU board's DMA page table.
*/
#ifndef MAME_PCS_CADMUS_QBUS_H
#define MAME_PCS_CADMUS_QBUS_H

#pragma once

#include <functional>
#include <vector>

class cadmus_qbus_device;

// a QBUS peripheral living in the I/O page
class cadmus_qbus_card
{
public:
	virtual ~cadmus_qbus_card() = default;

	// address range inside the 8 KB I/O page (byte offsets from 017760000)
	virtual u32 io_base() const = 0;
	virtual u32 io_size() const = 0;
	virtual u16 reg_r(u32 off) = 0;
	virtual void reg_w(u32 off, u16 data, u16 mask) = 0;
	virtual void bus_init() { }

	void attach(cadmus_qbus_device *bus, int slot) { m_bus = bus; m_slot = slot; }

protected:
	cadmus_qbus_device *m_bus = nullptr;
	int m_slot = 0;
};

class cadmus_qbus_device : public device_t
{
public:
	cadmus_qbus_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto irq_cb() { return m_irq_cb.bind(); }

	void set_dma_callbacks(std::function<u16 (u32)> r, std::function<void (u32, u16)> w) { m_dma_r = std::move(r); m_dma_w = std::move(w); }

	void add_card(cadmus_qbus_card &card);

	bool io_r(u32 off, u16 &data);
	bool io_w(u32 off, u16 data, u16 mask);
	u8 iack();
	void bus_init();

	// for cards
	void irq(int slot, u16 vector, bool state);
	u16 dma_r(u32 qaddr) { return m_dma_r(qaddr & 0x3ffffe); }
	void dma_w(u32 qaddr, u16 data) { m_dma_w(qaddr & 0x3ffffe, data); }

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	void update_irq();

	devcb_write_line m_irq_cb;
	std::function<u16 (u32)> m_dma_r;
	std::function<void (u32, u16)> m_dma_w;

	std::vector<cadmus_qbus_card *> m_cards;
	u16 m_pending[8];   // vector requested by each slot, 0 = none
	bool m_irq_state = false;
};

DECLARE_DEVICE_TYPE(CADMUS_QBUS, cadmus_qbus_device)

#endif // MAME_PCS_CADMUS_QBUS_H
