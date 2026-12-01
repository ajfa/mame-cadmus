// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    Spectra Logic disk controller as used by the PCS Cadmus ("sw" driver):
    RH70 style register file at QBUS 017776700, drive geometry kept in an
    EEPROM, 512-byte sectors, 22-bit DMA.
*/
#ifndef MAME_PCS_CADMUS_SW_H
#define MAME_PCS_CADMUS_SW_H

#pragma once

#include "cadmus_qbus.h"
#include "imagedev/harddriv.h"

class cadmus_sw_device : public device_t, public cadmus_qbus_card
{
public:
	cadmus_sw_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	template <typename T> void set_bus(T &&tag) { m_qbus.set_tag(std::forward<T>(tag)); }

	virtual u32 io_base() const override { return 0x1dc0; }
	virtual u32 io_size() const override { return 0x2c; }
	virtual u16 reg_r(u32 off) override;
	virtual void reg_w(u32 off, u16 data, u16 mask) override;
	virtual void bus_init() override { controller_clear(); }

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	static constexpr int CYLS = 823, HEADS = 10, SECTORS = 32;

	TIMER_CALLBACK_MEMBER(done);

	void controller_clear();
	void command(u16 func);
	void transfer(u16 func);
	void finish(bool error);
	bool present(int unit) const;
	void eeprom_defaults();

	required_device<cadmus_qbus_device> m_qbus;
	required_device_array<harddisk_image_device, 2> m_hd;

	emu_timer *m_timer = nullptr;

	u16 m_cs1 = 0, m_wc = 0, m_ba = 0, m_da = 0, m_cs2 = 0, m_er1 = 0, m_as = 0;
	u16 m_db = 0, m_of = 0, m_dc = 0, m_er2 = 0, m_bae = 0, m_cs3 = 0;
	bool m_ready = true, m_tre = false;
	bool m_vv[2] = { false, false };
	u16 m_cc[2] = { 0, 0 };
	u8 m_eeprom[2048];
};

DECLARE_DEVICE_TYPE(CADMUS_SW, cadmus_sw_device)

#endif // MAME_PCS_CADMUS_SW_H
