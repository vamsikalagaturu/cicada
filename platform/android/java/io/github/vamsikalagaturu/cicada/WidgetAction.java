package io.github.vamsikalagaturu.cicada;

import android.app.NotificationManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.util.Log;
import java.io.IOException;
import java.util.List;

/* A widget button: cicada://<command>/<timer id>/<duration ms>, or cicada://open/<tab>/0 */
public class WidgetAction extends BroadcastReceiver {
    @Override
    public void onReceive(Context c, Intent i) {
        Uri u = i.getData();
        if (u == null) return;
        List<String> p = u.getPathSegments();
        String cmd = u.getHost(), label = i.getStringExtra("label");
        int id = p.size() > 0 ? Integer.parseInt(p.get(0)) : 0;
        long dur = p.size() > 1 ? Long.parseLong(p.get(1)) : 0, at = System.currentTimeMillis();
        /* a row of a scrolling list, tapped off its buttons: the list's one template is this broadcast, so opening
         * the app comes through here. id is the tab. */
        if (cmd.equals("open")) {
            c.startActivity(new Intent(c, CicadaActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK).putExtra("tab", id));
            return;
        }
        Store s = Store.load(c);
        if (cmd.equals("t_add")) id = s.next;
        s.apply(cmd, id, dur, label == null ? "" : label, at);
        try {
            Store.queue(c, at, cmd, id, dur, label == null ? "" : label);
            s.save(c);
        } catch (IOException e) {
            Log.w("cicada", "widget " + cmd, e);
        }
        if (cmd.startsWith("t_") || cmd.equals("a_stop") || cmd.equals("a_snooze")) {
            Ringer.stop(id);
            c.getSystemService(NotificationManager.class).cancel(id);
        }
        Alarms.sync(c);
        Widgets.refreshAll(c);
    }
}
