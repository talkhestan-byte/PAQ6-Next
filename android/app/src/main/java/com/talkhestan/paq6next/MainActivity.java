package com.talkhestan.paq6next;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Bundle;
import android.view.View;
import android.view.inputmethod.InputMethodManager;
import android.content.Context;
import android.webkit.*;
import android.widget.*;
import java.util.ArrayList;

public class MainActivity extends Activity {
    private static final int FILE_PICKER = 4102;
    private WebView web;
    private ValueCallback<Uri[]> fileCallback;
    private SharedPreferences prefs;
    private EditText address;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getSharedPreferences("paq6next", MODE_PRIVATE);
        showConnectScreen();
    }

    private void showConnectScreen() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(28, 48, 28, 24);
        root.setBackgroundColor(0xff0b1220);
        TextView title = new TextView(this);
        title.setText("PAQ6-Next");
        title.setTextColor(0xffe8b84e);
        title.setTextSize(28);
        title.setPadding(0, 0, 0, 10);
        TextView help = new TextView(this);
        help.setText("نشانی سرور PAQ6-Next را وارد کنید. ابتدا سرویس داشبورد را روی رایانه اجرا کنید و تلفن و رایانه را به یک شبکه متصل کنید.");
        help.setTextColor(0xffedf4ff);
        help.setTextSize(15);
        help.setPadding(0, 0, 0, 22);
        address = new EditText(this);
        address.setSingleLine(true);
        address.setTextColor(0xff101827);
        address.setHintTextColor(0xff667085);
        address.setHint("http://192.168.1.100:8765");
        address.setText(prefs.getString("url", ""));
        address.setInputType( android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_VARIATION_URI);
        Button connect = new Button(this);
        connect.setText("اتصال به داشبورد");
        connect.setOnClickListener(v -> {
            String url = address.getText().toString().trim();
            if (url.isEmpty()) { address.setError("نشانی سرور را وارد کنید"); return; }
            if (!url.startsWith("http://") && !url.startsWith("https://")) url = "http://" + url;
            prefs.edit().putString("url", url).apply();
            ((InputMethodManager)getSystemService(Context.INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(address.getWindowToken(), 0);
            showWeb(url);
        });
        root.addView(title);
        root.addView(help);
        root.addView(address, new LinearLayout.LayoutParams(-1, -2));
        root.addView(connect, new LinearLayout.LayoutParams(-1, -2));
        setContentView(root);
    }

    private void showWeb(String url) {
        web = new WebView(this);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setDomStorageEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        web.setBackgroundColor(0xff0b1220);
        web.setWebViewClient(new WebViewClient());
        web.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (fileCallback != null) fileCallback.onReceiveValue(null);
                fileCallback = callback;
                Intent intent = params.createIntent();
                try { startActivityForResult(intent, FILE_PICKER); }
                catch (Exception e) { fileCallback = null; return false; }
                return true;
            }
        });
        setContentView(web);
        web.loadUrl(url);
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == FILE_PICKER && fileCallback != null) {
            Uri[] result = WebChromeClient.FileChooserParams.parseResult(resultCode, data);
            fileCallback.onReceiveValue(result);
            fileCallback = null;
        }
    }

    @Override public void onBackPressed() {
        if (web != null && web.canGoBack()) web.goBack();
        else new AlertDialog.Builder(this).setMessage("از داشبورد خارج شوید؟")
            .setNegativeButton("ادامه", (d,w) -> {}).setPositiveButton("خروج", (d,w) -> showConnectScreen()).show();
    }
}
