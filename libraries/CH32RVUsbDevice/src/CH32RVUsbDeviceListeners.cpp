/* add*Listener() / CH32RVUsbDevice::removeListener(): more receivers of an event beside its on*(), the same as
 * CH32RVUsbHost's (CH32RVUsbHostListeners.cpp).
 *
 * Each event keeps its one slot in its object as before. The first listener of an object's event puts a fan-out in
 * that slot (through the object's own on*(), so a class that has to start its delivery does so) and keeps the
 * on*() callback that was there as the object's first receiver; from then on on*() hands its callback to the table
 * (the class's ch32rv_usbd_*_primary). The code that delivers an event is not touched: a sketch that never adds a
 * listener links none of this, and an event no listener was added to links no table.
 *
 * A table holds CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT listeners of one event kind and as many objects, shared
 * by the objects of that class (two SerialUSB-like ports share the line state table).
 *
 * Normal context only (the slots change outside the interrupt, as on*()'s). */
#include "CH32RVUsbDevice.h"

#ifndef CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT
#define CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT 4
#endif

typedef CH32RVUsbDevice::BusEventCallback BusCb;
typedef CH32RVUsbDevice::ControlRequestObserver ObserveCb;
typedef CH32RVUsbDeviceCdcSerial::LineStateCallback LineStateCb;
typedef CH32RVUsbDeviceCdcSerial::LineCodingCallback LineCodingCb;
typedef CH32RVUsbDeviceMidi::PacketCallback PacketCb;
typedef CH32RVUsbDeviceHidKeyboard::OutputReportCallback KbdOutputCb;
typedef CH32RVUsbDeviceHidKeyboard::ProtocolCallback KbdProtocolCb;
typedef CH32RVUsbDeviceHidVendor::ReportCallback ReportCb;

extern bool (*ch32rv_usbd_bus_primary)(CH32RVUsbDevice *, const BusCb &);
extern bool (*ch32rv_usbd_observe_primary)(CH32RVUsbDevice *, const ObserveCb &);
extern bool (*ch32rv_usbd_line_state_primary)(CH32RVUsbDeviceCdcSerial *, const LineStateCb &);
extern bool (*ch32rv_usbd_line_coding_primary)(CH32RVUsbDeviceCdcSerial *, const LineCodingCb &);
extern bool (*ch32rv_usbd_midi_packet_primary)(CH32RVUsbDeviceMidi *, const PacketCb &);
extern bool (*ch32rv_usbd_kbd_output_primary)(CH32RVUsbDeviceHidKeyboard *, const KbdOutputCb &);
extern bool (*ch32rv_usbd_kbd_protocol_primary)(CH32RVUsbDeviceHidKeyboard *, const KbdProtocolCb &);
extern bool (*ch32rv_usbd_vendor_output_primary)(CH32RVUsbDeviceHidVendor *, const ReportCb &);
extern bool (*ch32rv_usbd_vendor_feature_primary)(CH32RVUsbDeviceHidVendor *, const ReportCb &);
extern BusCb ch32rv_usbd_bus_callback();
extern ObserveCb ch32rv_usbd_observe_callback();

namespace {

const uint8_t N = CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT;

/* The tables in use, for removeListener(); every member initialised, so the tables are constant-initialised and
 * the unused ones need no constructor. */
struct TableBase {
    TableBase *next = nullptr;
    bool (*remove)(TableBase *t, CH32RVUsbDeviceListenerId id) = nullptr;
};
TableBase *tables;
CH32RVUsbDeviceListenerId next_id = 1;

template <typename Owner, typename Cb> struct Table : TableBase {
    struct Slot {
        CH32RVUsbDeviceListenerId id = CH32RV_USB_DEVICE_INVALID_LISTENER_ID;
        Owner *owner = nullptr;
        Cb cb;
    };
    struct Taken {
        Owner *owner = nullptr;
        Cb primary;   /* the object's on*() */
    };
    Slot slots[N];
    Taken taken[N];
    bool on = false;
};

template <typename Owner, typename Cb> typename Table<Owner, Cb>::Taken *taken_of(Table<Owner, Cb> &t, Owner *o)
{
    for (auto &k : t.taken) {
        if (k.owner == o) {
            return &k;
        }
    }
    return nullptr;
}

template <typename Owner, typename Cb, Table<Owner, Cb> &T, typename Ev> void deliver(Owner *o, const Ev &e)
{
    auto *k = taken_of(T, o);
    if (k && k->primary) {
        k->primary(e);
    }
    for (const auto &s : T.slots) {
        if (s.id && s.owner == o) {
            s.cb(e);
        }
    }
}

template <typename Owner, typename Cb, Table<Owner, Cb> &T> bool set_primary(Owner *o, const Cb &cb)
{
    auto *k = taken_of(T, o);
    if (!k) {
        return false;   /* not taken over: on*() sets its slot itself */
    }
    k->primary = cb;
    return true;
}

template <typename Owner, typename Cb> bool remove_from(TableBase *base, CH32RVUsbDeviceListenerId id)
{
    auto *t = static_cast<Table<Owner, Cb> *>(base);
    for (auto &s : t->slots) {
        if (s.id == id) {
            s.id = CH32RV_USB_DEVICE_INVALID_LISTENER_ID;
            s.owner = nullptr;
            s.cb = nullptr;
            return true;
        }
    }
    return false;
}

/* A free slot of T for o's cb. The first of o: o's slot is read (current), then given the fan-out through o's own
 * on*() (install) while o is not in the table yet, so on*() still writes its slot; then o is taken over. */
template <typename Owner, typename Cb, Table<Owner, Cb> &T, typename Ev, typename Current, typename Install>
CH32RVUsbDeviceListenerId add(Owner *o, const Cb &cb, Current current, Install install,
                              bool (**primary)(Owner *, const Cb &))
{
    if (!cb) {
        return CH32RV_USB_DEVICE_INVALID_LISTENER_ID;
    }
    typename Table<Owner, Cb>::Slot *slot = nullptr;
    for (auto &s : T.slots) {
        if (!s.id) {
            slot = &s;
            break;
        }
    }
    if (!slot) {
        return CH32RV_USB_DEVICE_INVALID_LISTENER_ID;
    }
    if (!taken_of(T, o)) {
        auto *k = taken_of<Owner, Cb>(T, nullptr);
        if (!k) {
            return CH32RV_USB_DEVICE_INVALID_LISTENER_ID;   /* as many objects as slots already */
        }
        const Cb had = current(o);
        install(o, Cb([o](const Ev &e) { deliver<Owner, Cb, T, Ev>(o, e); }));
        k->owner = o;
        k->primary = had;
        if (!T.on) {
            *primary = set_primary<Owner, Cb, T>;
            T.remove = remove_from<Owner, Cb>;
            T.next = tables;
            tables = &T;
            T.on = true;
        }
    }
    slot->owner = o;
    slot->cb = cb;
    slot->id = next_id++;
    if (next_id == CH32RV_USB_DEVICE_INVALID_LISTENER_ID) {
        next_id = 1;
    }
    return slot->id;
}

Table<CH32RVUsbDevice, BusCb> bus;
Table<CH32RVUsbDevice, ObserveCb> observe;
Table<CH32RVUsbDeviceCdcSerial, LineStateCb> line_state;
Table<CH32RVUsbDeviceCdcSerial, LineCodingCb> line_coding;
Table<CH32RVUsbDeviceMidi, PacketCb> midi_packet;
Table<CH32RVUsbDeviceHidKeyboard, KbdOutputCb> kbd_output;
Table<CH32RVUsbDeviceHidKeyboard, KbdProtocolCb> kbd_protocol;
Table<CH32RVUsbDeviceHidVendor, ReportCb> vendor_output;
Table<CH32RVUsbDeviceHidVendor, ReportCb> vendor_feature;

}  // namespace

/* The classes' private slots, read by add() before the fan-out goes in. */
struct CH32RVUsbDeviceListeners {
    static LineStateCb lineState(CH32RVUsbDeviceCdcSerial *o) { return o->_onLineState; }
    static LineCodingCb lineCoding(CH32RVUsbDeviceCdcSerial *o) { return o->_onLineCoding; }
    static PacketCb packet(CH32RVUsbDeviceMidi *o) { return o->_onPacket; }
    static KbdOutputCb kbdOutput(CH32RVUsbDeviceHidKeyboard *o) { return o->_outputCallback; }
    static KbdProtocolCb kbdProtocol(CH32RVUsbDeviceHidKeyboard *o) { return o->_protocolCallback; }
    static ReportCb vendorOutput(CH32RVUsbDeviceHidVendor *o) { return o->_outputCallback; }
    static ReportCb vendorFeature(CH32RVUsbDeviceHidVendor *o) { return o->_featureCallback; }
};
typedef CH32RVUsbDeviceListeners L;

CH32RVUsbDeviceListenerId CH32RVUsbDevice::addBusEventListener(BusEventCallback callback)
{
    return add<CH32RVUsbDevice, BusCb, bus, CH32RVUsbBusEvent>(
        this, callback, [](CH32RVUsbDevice *) { return ch32rv_usbd_bus_callback(); },
        [](CH32RVUsbDevice *o, const BusCb &f) { o->onBusEvent(f); }, &ch32rv_usbd_bus_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDevice::addControlRequestListener(ControlRequestObserver observer)
{
    return add<CH32RVUsbDevice, ObserveCb, observe, CH32RVUsbDeviceControlRequestInfo>(
        this, observer, [](CH32RVUsbDevice *) { return ch32rv_usbd_observe_callback(); },
        [](CH32RVUsbDevice *o, const ObserveCb &f) { o->onAnyControlRequest(f); }, &ch32rv_usbd_observe_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceCdcSerial::addLineStateListener(LineStateCallback cb)
{
    return add<CH32RVUsbDeviceCdcSerial, LineStateCb, line_state, CH32RVUsbDeviceCdcLineState>(
        this, cb, L::lineState, [](CH32RVUsbDeviceCdcSerial *o, const LineStateCb &f) { o->onLineState(f); },
        &ch32rv_usbd_line_state_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceCdcSerial::addLineCodingListener(LineCodingCallback cb)
{
    return add<CH32RVUsbDeviceCdcSerial, LineCodingCb, line_coding, CH32RVUsbDeviceCdcLineCoding>(
        this, cb, L::lineCoding, [](CH32RVUsbDeviceCdcSerial *o, const LineCodingCb &f) { o->onLineCoding(f); },
        &ch32rv_usbd_line_coding_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceMidi::addPacketListener(PacketCallback cb)
{
    return add<CH32RVUsbDeviceMidi, PacketCb, midi_packet, CH32RVUsbDeviceMidiPacket>(
        this, cb, L::packet, [](CH32RVUsbDeviceMidi *o, const PacketCb &f) { o->onPacket(f); },
        &ch32rv_usbd_midi_packet_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceHidKeyboard::addOutputReportListener(OutputReportCallback callback)
{
    return add<CH32RVUsbDeviceHidKeyboard, KbdOutputCb, kbd_output, CH32RVUsbDeviceHidKeyboardOutputReport>(
        this, callback, L::kbdOutput,
        [](CH32RVUsbDeviceHidKeyboard *o, const KbdOutputCb &f) { o->onOutputReport(f); },
        &ch32rv_usbd_kbd_output_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceHidKeyboard::addProtocolListener(ProtocolCallback callback)
{
    return add<CH32RVUsbDeviceHidKeyboard, KbdProtocolCb, kbd_protocol, CH32RVUsbDeviceHidProtocolEvent>(
        this, callback, L::kbdProtocol,
        [](CH32RVUsbDeviceHidKeyboard *o, const KbdProtocolCb &f) { o->onProtocol(f); },
        &ch32rv_usbd_kbd_protocol_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceHidVendor::addOutputReportListener(ReportCallback callback)
{
    return add<CH32RVUsbDeviceHidVendor, ReportCb, vendor_output, CH32RVUsbDeviceHidReport>(
        this, callback, L::vendorOutput,
        [](CH32RVUsbDeviceHidVendor *o, const ReportCb &f) { o->onOutputReport(f); },
        &ch32rv_usbd_vendor_output_primary);
}

CH32RVUsbDeviceListenerId CH32RVUsbDeviceHidVendor::addFeatureReportListener(ReportCallback callback)
{
    return add<CH32RVUsbDeviceHidVendor, ReportCb, vendor_feature, CH32RVUsbDeviceHidReport>(
        this, callback, L::vendorFeature,
        [](CH32RVUsbDeviceHidVendor *o, const ReportCb &f) { o->onFeatureReport(f); },
        &ch32rv_usbd_vendor_feature_primary);
}

bool CH32RVUsbDevice::removeListener(CH32RVUsbDeviceListenerId listenerId)
{
    if (listenerId == CH32RV_USB_DEVICE_INVALID_LISTENER_ID) {
        return false;
    }
    for (TableBase *t = tables; t; t = t->next) {
        if (t->remove(t, listenerId)) {
            return true;
        }
    }
    return false;
}
