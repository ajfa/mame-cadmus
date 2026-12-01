// license:BSD-3-Clause
// copyright-holders:ajfa
/*
    DEC TS11 compatible tape subsystem on the PCS Cadmus QBUS (017772520),
    backed by a SIMH .tap image.
*/
#ifndef MAME_PCS_CADMUS_TS_H
#define MAME_PCS_CADMUS_TS_H

#pragma once

#include "cadmus_qbus.h"
#include "imagedev/simh_tape_image.h"

#include <vector>

class cadmus_ts_device : public device_t, public cadmus_qbus_card
{
public:
	cadmus_ts_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	template <typename T> void set_bus(T &&tag) { m_qbus.set_tag(std::forward<T>(tag)); }

	virtual u32 io_base() const override { return 0x1550; }
	virtual u32 io_size() const override { return 4; }
	virtual u16 reg_r(u32 off) override;
	virtual void reg_w(u32 off, u16 data, u16 mask) override;
	virtual void bus_init() override { subsystem_init(); }

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	void subsystem_init();
	void command(u32 pkt);
	void message(u16 tc, u16 rbpcr);
	simh_tape_file *tape() const;

	required_device<cadmus_qbus_device> m_qbus;
	required_device<simh_tape_image_device> m_tape;

	u16 m_tssr = 0;
	u16 m_xst0 = 0;
	u32 m_msgbuf = 0;
	u16 m_msglen = 0;
	bool m_have_chr = false;
	bool m_ie = false;
	std::vector<u8> m_buf;
	std::vector<u8> m_left; // rest of a record a short read did not take
};

DECLARE_DEVICE_TYPE(CADMUS_TS, cadmus_ts_device)

#endif // MAME_PCS_CADMUS_TS_H
