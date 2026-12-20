"""Copy the verified GummyGram release signer to a GitHub environment secret on Windows."""

import tkinter as tk
from tkinter import ttk

import win32clipboard as clipboard
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from gummy_update_keys import LOCAL_KEYS, PUBLIC, SIGNER, public_x, read_public


def release_pem(password):
    manifest, _ = read_public(PUBLIC)
    key = serialization.load_pem_private_key((LOCAL_KEYS / SIGNER).read_bytes(), password)
    if not isinstance(key, Ed25519PrivateKey) or public_x(key) != manifest["keys"][0]["x"]:
        raise ValueError("Not the authorized release signer")
    return key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                             serialization.NoEncryption()).decode("ascii")


def setup(window):
    window.title("GummyGram - Release key")
    window.resizable(False, False)
    panel = ttk.Frame(window, padding=20)
    panel.pack()
    ttk.Label(panel, text="GUMMY_RELEASE_KEY", font=("Segoe UI", 14, "bold")).pack(anchor="w")
    ttk.Label(panel, text="PH4N7OMx/Gdesktop  /  gummygram-stable\n"
              "Paste only into the GitHub Secret field. Other apps can read the clipboard.").pack(
                  anchor="w", pady=(6, 14))
    status = tk.StringVar(value="Enter the passphrase used when you created the keys.")
    row = ttk.Frame(panel)
    row.pack(fill="x")
    entry = ttk.Entry(row, show="*", exportselection=False)
    entry.pack(side="left", fill="x", expand=True)
    entry.focus_set()
    sequence = None

    def paste():
        try:
            text = window.clipboard_get()
        except tk.TclError:
            status.set("No text available. Type the passphrase instead.")
            return
        entry.delete(0, tk.END)
        entry.insert(0, text)

    def close():
        if sequence is not None:
            try:
                clipboard.OpenClipboard(window.winfo_id())
                try:
                    if clipboard.GetClipboardSequenceNumber() == sequence:
                        clipboard.EmptyClipboard()
                finally:
                    clipboard.CloseClipboard()
            except clipboard.error:
                window.after(500, close)
                return
        window.destroy()

    def copy():
        nonlocal sequence
        try:
            pem = release_pem(entry.get().encode("utf-8"))
        except (InvalidSignature, OSError, ValueError, TypeError, KeyError):
            status.set("Check the passphrase and matching release key files.")
            return
        try:
            exclude = clipboard.RegisterClipboardFormat("ExcludeClipboardContentFromMonitorProcessing")
            clipboard.OpenClipboard(window.winfo_id())
            try:
                clipboard.EmptyClipboard()
                clipboard.SetClipboardData(exclude, bytes(4))
                clipboard.SetClipboardText(pem, clipboard.CF_UNICODETEXT)
                sequence = clipboard.GetClipboardSequenceNumber()
            finally:
                clipboard.CloseClipboard()
        except clipboard.error:
            status.set("Clipboard busy. Try again.")
            return
        entry.delete(0, tk.END)
        for widget in (entry, paste_button, copy_button):
            widget.configure(state="disabled")
        status.set("Copied. Paste into Secret now. Clipboard clears on close or in 60 seconds.")
        window.after(60000, close)

    paste_button = ttk.Button(row, text="Paste password", command=paste)
    paste_button.pack(side="right", padx=(8, 0))
    ttk.Label(panel, textvariable=status).pack(anchor="w", pady=12)
    ttk.Button(panel, text="Close", command=close).pack(side="right")
    copy_button = ttk.Button(panel, text="Copy release key", command=copy)
    copy_button.pack(side="right", padx=8)
    window.protocol("WM_DELETE_WINDOW", close)


if __name__ == "__main__":
    root = tk.Tk()
    setup(root)
    root.mainloop()
