// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - USB-OTG serial link for DGT boards on Android (used by
// src/libs/dgt/seriallink_android.cpp over JNI).
//
// Android apps cannot open serial ports (/dev/ttyACM*). The DGT SmartBoard USB is a
// USB CDC-ACM device (vendor 0x045B); this class drives it with the Android USB host
// API: claims the data interface, sets 9600 baud 8N1 (SET_LINE_CODING), switches DTR/RTS
// on (SET_CONTROL_LINE_STATE) and reads the bulk-in endpoint in a thread of its own into
// a buffer, which the C++ side fetches with read().
//
// Names: "usb:<vendor>:<product>" in hex (e.g. usb:045b:8111), stable across re-plugging.
// Permission: the manifest's USB_DEVICE_ATTACHED filter (res/xml/device_filter.xml) lets
// Android offer mbChess when the board is plugged in, which grants the permission. Other
// devices (or a refused dialog) get a permission request here; open() then fails with
// lastError() == "permission" and mbChess tries again later.
package io.github.mbergmann_sh.mbchess;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbConstants;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbEndpoint;
import android.hardware.usb.UsbInterface;
import android.hardware.usb.UsbManager;
import android.os.Build;

import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.Locale;

public class UsbSerial
{
    private static final String ACTION_PERMISSION = "io.github.mbergmann_sh.mbchess.USB_PERMISSION";
    private static final int CDC_SET_LINE_CODING = 0x20;
    private static final int CDC_SET_CONTROL_LINE_STATE = 0x22;
    private static final int USB_CLASS_CDC_DATA = 0x0A;
    private static final int USB_CLASS_COMM = 0x02;
    private static final int FLAG_MUTABLE = 0x02000000;   // PendingIntent.FLAG_MUTABLE (API 31)
    private static final int RECEIVER_NOT_EXPORTED = 0x4; // Context.RECEIVER_NOT_EXPORTED (API 33)

    private static String s_lastError = "";
    private static long s_lastRequest = 0;

    private final Context m_context;
    private final UsbDevice m_device;
    private final UsbDeviceConnection m_connection;
    private final UsbInterface m_control;
    private final UsbInterface m_data;
    private final UsbEndpoint m_in;
    private final UsbEndpoint m_out;
    private final ByteArrayOutputStream m_buffer = new ByteArrayOutputStream();
    private final Object m_lock = new Object();
    private volatile boolean m_running = true;
    private volatile boolean m_lost = false;
    private Thread m_reader;
    private BroadcastReceiver m_detachReceiver;

    public static String lastError()
    {
        return s_lastError;
    }

    private static String portName(UsbDevice d)
    {
        return String.format(Locale.ROOT, "usb:%04x:%04x", d.getVendorId(), d.getProductId());
    }

    private static UsbManager manager(Context ctx)
    {
        return (UsbManager) ctx.getSystemService(Context.USB_SERVICE);
    }

    // One entry per USB device that could be a serial board:
    // "name\tvendor\tproduct\tdescription\tmanufacturer" (vendor/product decimal).
    public static String[] listDevices(Context ctx)
    {
        ArrayList<String> list = new ArrayList<>();
        UsbManager m = manager(ctx);
        if (m == null)
            return new String[0];
        for (UsbDevice d : m.getDeviceList().values()) {
            if (findInterface(d, USB_CLASS_CDC_DATA) == null)
                continue;
            String product = null, maker = null;
            try { // needs the permission on newer Android versions
                product = d.getProductName();
                maker = d.getManufacturerName();
            } catch (SecurityException e) {
                // ignore
            }
            if (product == null)
                product = d.getVendorId() == 0x045B ? "DGT board (USB)" : "USB serial device";
            if (maker == null)
                maker = "";
            list.add(portName(d) + "\t" + d.getVendorId() + "\t" + d.getProductId() + "\t"
                     + product.replace('\t', ' ') + "\t" + maker.replace('\t', ' '));
        }
        return list.toArray(new String[0]);
    }

    private static UsbInterface findInterface(UsbDevice d, int usbClass)
    {
        for (int i = 0; i < d.getInterfaceCount(); ++i) {
            UsbInterface intf = d.getInterface(i);
            if (intf.getInterfaceClass() == usbClass)
                return intf;
        }
        return null;
    }

    private static UsbDevice findDevice(Context ctx, String name)
    {
        UsbManager m = manager(ctx);
        if (m == null)
            return null;
        for (UsbDevice d : m.getDeviceList().values()) {
            if (portName(d).equalsIgnoreCase(name) || d.getDeviceName().equals(name))
                return d;
        }
        return null;
    }

    private static void requestPermission(Context ctx, UsbDevice d)
    {
        // at most every 10 s, the watcher of mbChess asks again and again
        long now = System.currentTimeMillis();
        if (now - s_lastRequest < 10000)
            return;
        s_lastRequest = now;
        Intent intent = new Intent(ACTION_PERMISSION);
        intent.setPackage(ctx.getPackageName());
        int flags = Build.VERSION.SDK_INT >= 31 ? FLAG_MUTABLE : 0;
        PendingIntent pi = PendingIntent.getBroadcast(ctx, 0, intent, flags);
        manager(ctx).requestPermission(d, pi);
    }

    // Opens the device; null if not possible (see lastError(): "notfound", "permission"
    // or a message).
    public static UsbSerial open(Context ctx, String name, int baud)
    {
        s_lastError = "";
        UsbDevice d = findDevice(ctx, name);
        if (d == null) {
            s_lastError = "notfound";
            return null;
        }
        UsbManager m = manager(ctx);
        if (!m.hasPermission(d)) {
            requestPermission(ctx, d);
            s_lastError = "permission";
            return null;
        }
        UsbInterface data = findInterface(d, USB_CLASS_CDC_DATA);
        if (data == null) {
            s_lastError = "No CDC-ACM serial interface on " + name;
            return null;
        }
        UsbEndpoint in = null, out = null;
        for (int i = 0; i < data.getEndpointCount(); ++i) {
            UsbEndpoint e = data.getEndpoint(i);
            if (e.getType() != UsbConstants.USB_ENDPOINT_XFER_BULK)
                continue;
            if (e.getDirection() == UsbConstants.USB_DIR_IN)
                in = e;
            else
                out = e;
        }
        if (in == null || out == null) {
            s_lastError = "No bulk endpoints on " + name;
            return null;
        }
        UsbDeviceConnection c = m.openDevice(d);
        if (c == null) {
            s_lastError = "The USB device " + name + " cannot be opened";
            return null;
        }
        UsbInterface control = findInterface(d, USB_CLASS_COMM);
        if (control != null)
            c.claimInterface(control, true);
        if (!c.claimInterface(data, true)) {
            c.close();
            s_lastError = "The USB device " + name + " is in use";
            return null;
        }
        UsbSerial s = new UsbSerial(ctx, d, c, control, data, in, out);
        s.setLine(baud);
        s.start();
        return s;
    }

    private UsbSerial(Context ctx, UsbDevice d, UsbDeviceConnection c, UsbInterface control,
                      UsbInterface data, UsbEndpoint in, UsbEndpoint out)
    {
        m_context = ctx;
        m_device = d;
        m_connection = c;
        m_control = control;
        m_data = data;
        m_in = in;
        m_out = out;
    }

    private void setLine(int baud)
    {
        int index = m_control != null ? m_control.getId() : 0;
        // 8N1: dwDTERate, bCharFormat 0 (1 stop bit), bParityType 0, bDataBits 8
        byte[] coding = { (byte) (baud & 0xff), (byte) ((baud >> 8) & 0xff), (byte) ((baud >> 16) & 0xff),
                          (byte) ((baud >> 24) & 0xff), 0, 0, 8 };
        m_connection.controlTransfer(0x21, CDC_SET_LINE_CODING, 0, index, coding, coding.length, 1000);
        m_connection.controlTransfer(0x21, CDC_SET_CONTROL_LINE_STATE, 0x03, index, null, 0, 1000); // DTR + RTS
    }

    private void start()
    {
        m_detachReceiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent)
            {
                UsbDevice d = deviceOf(intent);
                if (d != null && d.getDeviceName().equals(m_device.getDeviceName()))
                    lost();
            }
        };
        IntentFilter filter = new IntentFilter(UsbManager.ACTION_USB_DEVICE_DETACHED);
        try {
            if (Build.VERSION.SDK_INT >= 33)
                m_context.registerReceiver(m_detachReceiver, filter, RECEIVER_NOT_EXPORTED);
            else
                m_context.registerReceiver(m_detachReceiver, filter);
        } catch (Exception e) {
            m_detachReceiver = null;
        }
        m_reader = new Thread(new Runnable() {
            @Override
            public void run()
            {
                byte[] buf = new byte[Math.max(64, m_in.getMaxPacketSize())];
                int idle = 0;
                while (m_running) {
                    int n = m_connection.bulkTransfer(m_in, buf, buf.length, 200);
                    if (n > 0) {
                        idle = 0;
                        synchronized (m_lock) {
                            m_buffer.write(buf, 0, n);
                            m_lock.notifyAll();
                        }
                    } else if (n < 0 && ++idle % 10 == 0
                               && findDevice(m_context, m_device.getDeviceName()) == null) {
                        // -1 is also a plain timeout: only a vanished device counts as lost
                        // (in case the detach broadcast does not arrive)
                        lost();
                    }
                }
            }
        }, "mbChess DGT USB");
        m_reader.setDaemon(true);
        m_reader.start();
    }

    @SuppressWarnings("deprecation")
    private static UsbDevice deviceOf(Intent intent)
    {
        if (Build.VERSION.SDK_INT >= 33)
            return intent.getParcelableExtra(UsbManager.EXTRA_DEVICE, UsbDevice.class);
        return intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
    }

    private void lost()
    {
        m_lost = true;
        m_running = false;
        synchronized (m_lock) {
            m_lock.notifyAll();
        }
    }

    public boolean isLost()
    {
        return m_lost;
    }

    public int available()
    {
        synchronized (m_lock) {
            return m_buffer.size();
        }
    }

    public byte[] read()
    {
        synchronized (m_lock) {
            byte[] b = m_buffer.toByteArray();
            m_buffer.reset();
            return b;
        }
    }

    // Blocks up to ms milliseconds until there is something to read.
    public boolean waitForData(int ms)
    {
        long end = System.currentTimeMillis() + ms;
        synchronized (m_lock) {
            while (m_buffer.size() == 0 && !m_lost) {
                long left = end - System.currentTimeMillis();
                if (left <= 0)
                    break;
                try {
                    m_lock.wait(left);
                } catch (InterruptedException e) {
                    break;
                }
            }
            return m_buffer.size() > 0;
        }
    }

    public boolean write(byte[] data)
    {
        if (m_lost)
            return false;
        int done = 0;
        while (done < data.length) {
            byte[] chunk = data;
            int len = data.length - done;
            if (done > 0) {
                chunk = new byte[len];
                System.arraycopy(data, done, chunk, 0, len);
            }
            int n = m_connection.bulkTransfer(m_out, chunk, len, 1000);
            if (n <= 0)
                return false;
            done += n;
        }
        return true;
    }

    public void close()
    {
        m_running = false;
        if (m_reader != null) {
            try {
                m_reader.join(500);
            } catch (InterruptedException e) {
                // ignore
            }
        }
        if (m_detachReceiver != null) {
            try {
                m_context.unregisterReceiver(m_detachReceiver);
            } catch (Exception e) {
                // ignore
            }
            m_detachReceiver = null;
        }
        try {
            m_connection.releaseInterface(m_data);
            if (m_control != null)
                m_connection.releaseInterface(m_control);
        } catch (Exception e) {
            // ignore
        }
        m_connection.close();
    }
}
