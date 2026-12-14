package io.github.vamsikalagaturu.cicada;

import android.app.Activity;
import android.appwidget.AppWidgetManager;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.Switch;
import android.widget.TextView;

/* What one dial widget shows around its hub. Opens when the widget is added (cancelling removes it, as Android
 * does for any widget with a configure step) and again from the launcher's widget settings. */
public class DialSettings extends Activity {
    static final String DAY = "day", DATE = "date", ALARM = "alarm";
    private static final String PREFS = "dial";
    private static final float PREVIEW_DP = 160;
    private int id;

    /* every option starts on */
    static boolean shows(Context c, int id, String what) {
        return c.getSharedPreferences(PREFS, MODE_PRIVATE).getBoolean(id + "." + what, true);
    }

    static void forget(Context c, int[] ids) {
        SharedPreferences.Editor e = c.getSharedPreferences(PREFS, MODE_PRIVATE).edit();
        for (int id : ids)
            for (String what : new String[] {DAY, DATE, ALARM}) e.remove(id + "." + what);
        e.apply();
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        id = getIntent().getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, AppWidgetManager.INVALID_APPWIDGET_ID);
        if (id == AppWidgetManager.INVALID_APPWIDGET_ID) {
            finish();
            return;
        }
        setResult(RESULT_CANCELED, result());
        setContentView(R.layout.dial_settings);
        getWindow().setGravity(Gravity.BOTTOM);
        getWindow().setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        row(R.id.s_day, DAY, "Day", "Mon");
        row(R.id.s_date, DATE, "Date", "14");
        row(R.id.s_alarm, ALARM, "Next alarm", "07:00, when one is on");
        preview();
        findViewById(R.id.s_done).setOnClickListener(v -> {
            Widgets.refreshAll(this);
            setResult(RESULT_OK, result());
            finish();
        });
    }

    private Intent result() {
        return new Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, id);
    }

    private void row(int row, String what, String name, String example) {
        View r = findViewById(row);
        ((TextView) r.findViewById(R.id.r_name)).setText(name);
        ((TextView) r.findViewById(R.id.r_example)).setText(example);
        Switch s = r.findViewById(R.id.r_switch);
        s.setChecked(shows(this, id, what));
        s.setOnCheckedChangeListener((v, on) -> {
            getSharedPreferences(PREFS, MODE_PRIVATE).edit().putBoolean(id + "." + what, on).apply();
            preview();
        });
        r.findViewById(R.id.r_row).setOnClickListener(v -> s.toggle());
    }

    /* the widget itself, built as the launcher would build it at this size */
    private void preview() {
        FrameLayout box = findViewById(R.id.s_preview);
        box.removeAllViews();
        box.addView(Widgets.dialFor(this, id, PREVIEW_DP).apply(this, box));
    }
}
