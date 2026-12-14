package io.github.vamsikalagaturu.cicada;

import android.content.Context;

public class DialWidget extends ClockWidget {
    @Override
    public void onDeleted(Context c, int[] ids) {
        DialSettings.forget(c, ids);
    }
}
