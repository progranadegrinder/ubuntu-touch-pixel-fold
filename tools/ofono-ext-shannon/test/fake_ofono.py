#!/usr/bin/python3
"""org.ofono with one modem; argv[1]: ok | noims | inactive | fail | nocscf"""
import sys, dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
DBusGMainLoop(set_as_default=True)
mode = sys.argv[1]
bus = dbus.SessionBus()
name = dbus.service.BusName("org.ofono", bus)
S = lambda d: dbus.Dictionary(d, signature="sv")
class Ctx(dbus.service.Object):
    active, polls = mode not in ("inactive", "fail"), 0
    def props(self):
        p = {"Active": dbus.Boolean(self.active), "Type": "ims", "Protocol": "dual", "Settings": S({}), "IPv6.Settings": S({})}
        if self.active:
            Ctx.polls += 1
            p["Settings"] = S({"Interface": "rmnet1", "Method": "static", "Address": "192.0.2.1", "Netmask": "255.255.255.255"})
            if mode != "nocscf" and Ctx.polls > 2:
                p["Settings"]["ProxyCSCF"] = dbus.Array(["192.0.2.2", "192.0.2.3", "192.0.2.2"], signature="s")
                p["Settings"]["DomainNameServers"] = dbus.Array(["192.0.2.9"], signature="s")
                p["IPv6.Settings"] = S({"Address": "2001:db8::1", "PrefixLength": dbus.Byte(64), "ProxyCSCF": dbus.Array(["2001:db8::2"], signature="s")})
        return S(p)
    @dbus.service.method("org.ofono.ConnectionContext", out_signature="a{sv}")
    def GetProperties(self): return self.props()
    @dbus.service.method("org.ofono.ConnectionContext", in_signature="sv")
    def SetProperty(self, k, v):
        if mode == "fail": raise dbus.DBusException("no", name="org.ofono.Error.Failed")
        assert k == "Active" and v == True; Ctx.active = True
class Modem(dbus.service.Object):
    @dbus.service.method("org.ofono.ConnectionManager", out_signature="a(oa{sv})")
    def GetContexts(self):
        l = [("/ril_0/context1", S({"Active": True, "Type": "internet"}))]
        if mode != "noims": l.append(("/ril_0/context3", ctx.props()))
        return dbus.Array(l, signature="(oa{sv})")
ctx = Ctx(bus, "/ril_0/context3"); m = Modem(bus, "/ril_0")
print("ready", flush=True); GLib.MainLoop().run()
