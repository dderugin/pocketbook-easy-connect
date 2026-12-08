#!/usr/bin/env python3
"""Use the actual tab buttons against real local SSH and FTP daemons."""
from contextlib import contextmanager
from pathlib import Path
import json
import ftplib
import io
import os
import pwd
import select
import shutil
import socket
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from ui_test_support import wait_exit_scan

ROOT=Path(__file__).resolve().parents[1]
BINARY=Path(sys.argv.pop(1)).resolve()
_next_version=list(map(int,json.loads((ROOT/'config/pocketbook.json').read_text())['version'].split('.')))
_next_version[-1]+=1
NEXT_VERSION='.'.join(map(str,_next_version))

@unittest.skipIf(os.geteuid()==0,'run current-user session tests without root')
class SessionTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='easy-connect-tabs-')
        self.root=Path(self.temp.name)
        self.addCleanup(self.temp.cleanup)
        self.share=self.root/'books'
        self.share.mkdir()
        (self.root/'bin').mkdir()
        (self.root/'state').mkdir()
        shutil.copy2(BINARY.with_name('easy-connect'),self.root/'bin/easy-connect')
        for name in ('dropbear','dropbearkey','vsftpd'):
            shutil.copy2(ROOT/'work/stage/bin'/name,self.root/'bin'/name)
        self.key=self.root/'client'
        subprocess.run(['ssh-keygen','-q','-t','ed25519','-N','','-f',str(self.key)],check=True)
        shutil.copy2(self.key.with_suffix('.pub'),self.root/'state/authorized_keys')
        self.password='separate FTP session password'
        subprocess.run([sys.executable,str(ROOT/'tools/set-password.py'),str(self.root/'state'),'--service','ftp','--stdin'],
                       input=self.password+'\n',text=True,check=True,capture_output=True)
        ports=set()
        while len(ports)<4:
            with socket.socket() as sock:
                sock.bind(('127.0.0.1',0)); ports.add(sock.getsockname()[1])
        self.ssh_port,self.ftp_port,self.passive,self.new_port=ports
        (self.root/'easy-connect.conf').write_text(f'bind_address=127.0.0.1\nauth=key\n'
            f'ssh_port={self.ssh_port}\nftp_port={self.ftp_port}\npasv_min={self.passive}\npasv_max={self.passive}\n'
            f'ftp_root={self.share}\n')
        self.err=tempfile.TemporaryFile(mode='w+t')
        self.addCleanup(self.err.close)
        self.open_ui()
        self.addCleanup(self.close_ui)

    def open_ui(self):
        self.process=subprocess.Popen([str(BINARY)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=self.err,
            text=True,bufsize=1,env=dict(os.environ,EC_UI_ROOT=str(self.root),EC_UI_EVENTS='-', EC_UI_ADDRESS='127.0.0.1',
                                      EC_UI_SCANNER=str(self.root/'scanner.app'), EC_UI_EXIT_SCAN_TIMEOUT_MS='1000', EC_UI_HELPER='1'))
        self.pending=b''

    def command(self,value):
        self.process.stdin.write(value+'\n'); self.process.stdin.flush()
        while True:
            while b'\n' not in self.pending:
                ready,_,_=select.select([self.process.stdout],[],[],10)
                self.assertTrue(ready,'UI command timed out: '+value)
                chunk=os.read(self.process.stdout.fileno(),4096)
                self.assertTrue(chunk,'UI exited unexpectedly')
                self.pending+=chunk
            line,self.pending=self.pending.split(b'\n',1)
            if line.strip()==b'UI_EVENT_DONE': return

    def close_ui(self, stop=True):
        if not self.process.stdin.closed:
            self.process.stdin.close()
        if self.process.poll() is None:
            self.process.wait(timeout=10)
        self.process.stdout.close()
        wait_exit_scan(self.root)
        self.err.seek(0)
        self.assertNotIn('InkView helper was killed or reaped', self.err.read())
        if stop:
            subprocess.run([str(BINARY.with_name('easy-connect')), '--root', str(self.root), 'background-stop', 'both'],
                           capture_output=True, timeout=12, check=True)

    def tab(self,tab): self.command('press ' + tab + '-tab')
    def start(self,tab):
        self.tab(tab)
        self.assertIn('Start ' + tab.upper(), self.ui_text())
        self.command('press service-toggle')

    def stop(self,tab):
        self.tab(tab)
        self.assertIn('Stop ' + tab.upper(), self.ui_text())
        self.command('press service-toggle')

    def ssh(self):
        user=pwd.getpwuid(os.geteuid()).pw_name
        result=subprocess.run(['ssh','-F','/dev/null','-p',str(self.ssh_port),'-i',str(self.key),
            '-o','IdentityAgent=none','-o','IdentitiesOnly=yes','-o','BatchMode=yes',
            '-o','StrictHostKeyChecking=no','-o',f'UserKnownHostsFile={self.root}/known_hosts',
            f'{user}@127.0.0.1','printf session-alive'],capture_output=True,text=True,timeout=10)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual(result.stdout,'session-alive')

    @contextmanager
    def ftp(self,user=None,password=None):
        client=ftplib.FTP(timeout=5)
        try:
            client.connect('127.0.0.1',self.ftp_port)
            client.login(user or pwd.getpwuid(os.geteuid()).pw_name,password or self.password)
            yield client
        finally: client.close()

    def assert_closed(self,port):
        with socket.socket() as sock:
            sock.settimeout(2)
            self.assertNotEqual(sock.connect_ex(('127.0.0.1',port)),0)

    def ui_text(self):
        path = self.root / 'screen.txt'
        self.command('text ' + str(path))
        return path.read_text()

    def test_staged_update_and_version_dialog_leave_background_connections_running(self):
        self.start('ssh'); self.start('ftp')
        stage=Path(str(self.root)+'-ota-new');stage.mkdir()
        self.addCleanup(lambda: shutil.rmtree(stage,ignore_errors=True))
        (stage/'.ready').write_text('EC-OTA-SHARED-1\npocketbook-armv7-softfp\n'+NEXT_VERSION+'\n'+'a'*64+'\n632 610\n')
        with self.ftp() as ftp:
            self.command('press version');self.command('dialog 1')
            self.command('press check-updates');self.command('dialog 2')
            ftp.storbinary('STOR after-later.txt',io.BytesIO(b'service preserved'))
            self.ssh()
            self.close_ui(stop=False);self.open_ui()
            self.assertIn('Update ready',self.ui_text())
            ftp.storbinary('STOR after-reopen.txt',io.BytesIO(b'still running'))
            self.ssh()
        self.assertFalse((self.root/'.ota-first-run').exists())
        self.stop('ssh');self.stop('ftp')

    def test_wifi_overlay_preserves_running_services_and_ftp_session(self):
        self.start('ssh'); self.start('ftp')
        with self.ftp() as ftp:
            self.command('network')
            self.command('press connect-wifi'); self.command('hide')
            ftp.storbinary('STOR during-wifi.txt', io.BytesIO(b'connection preserved'))
            self.ssh()
            self.command('background'); self.command('wifi-result -1')
            self.command('foreground')
            self.assertIn('cancelled or failed', self.ui_text())
            self.command('press connect-wifi'); self.command('network 192.0.2.1')
            self.command('wifi-result 0')
            ftp.storbinary('STOR after-wifi.txt', io.BytesIO(b'still connected'))
            self.ssh()
        self.assertEqual((self.share/'during-wifi.txt').read_bytes(), b'connection preserved')
        self.assertEqual((self.share/'after-wifi.txt').read_bytes(), b'still connected')
        self.stop('ssh'); self.stop('ftp')

    def test_stop_ssh_leaves_ftp_session_and_transfers_running(self):
        self.start('ssh'); self.start('ftp'); self.ssh()
        with self.ftp() as ftp:
            self.stop('ssh')
            self.assert_closed(self.ssh_port)
            ftp.storbinary('STOR after-ssh-stop.txt',io.BytesIO(b'FTP still running'))
            self.assertEqual((self.share/'after-ssh-stop.txt').read_bytes(),b'FTP still running')
        self.stop('ftp'); self.assert_closed(self.ftp_port)

    def test_stop_ftp_leaves_ssh_running(self):
        self.start('ssh'); self.start('ftp')
        self.stop('ftp'); self.assert_closed(self.ftp_port); self.ssh()
        self.stop('ssh'); self.assert_closed(self.ssh_port)

    def prepare_scanner(self):
        scanner = self.root / 'scanner.app'
        scanner.write_text(f'#!{sys.executable}\nimport time\nfrom pathlib import Path\n'
            f'while not Path({str(self.root / "finish-scan")!r}).exists(): time.sleep(.02)\n'
            'print("Scan finished", flush=True)\ntime.sleep(60)\n')
        scanner.chmod(0o755)

    def test_library_refresh_preserves_active_ssh_and_ftp_through_scanner_background(self):
        self.prepare_scanner()
        self.start('ssh'); self.start('ftp')
        user = pwd.getpwuid(os.geteuid()).pw_name
        client = subprocess.Popen(['ssh', '-F', '/dev/null', '-p', str(self.ssh_port),
            '-i', str(self.key), '-o', 'IdentityAgent=none', '-o', 'IdentitiesOnly=yes',
            '-o', 'BatchMode=yes', '-o', 'StrictHostKeyChecking=no',
            '-o', f'UserKnownHostsFile={self.root}/known_hosts', f'{user}@127.0.0.1', 'exec cat'],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        def round_trip(line):
            client.stdin.write(line + '\n'); client.stdin.flush()
            ready, _, _ = select.select([client.stdout], [], [], 5)
            self.assertTrue(ready, 'existing SSH session stopped responding')
            self.assertEqual(client.stdout.readline(), line + '\n')
        try:
            round_trip('before refresh')
            with self.ftp() as ftp:
                with ftp.transfercmd('STOR still-connected.txt') as data:
                    data.sendall(b'before refresh\n')
                    self.command('press refresh-library')
                    self.assertIn('Refreshing library', self.ui_text())
                    self.command('background'); self.command('hide')
                    round_trip('during refresh')
                    data.sendall(b'during refresh\n')
                ftp.voidresp()
                (self.root / 'finish-scan').touch()
                self.command('wait 500')
                self.command('hide')  # Late firmware hide after completion.
                round_trip('after refresh')
                self.assertIn('still-connected.txt', ftp.nlst())
                self.command('show')
                self.assertIn('Library refresh finished', self.ui_text())
            self.assertEqual((self.share / 'still-connected.txt').read_bytes(),
                             b'before refresh\nduring refresh\n')
        finally:
            client.stdin.close()
            if client.poll() is None:
                client.terminate(); client.wait(timeout=5)
            client.stdout.close(); client.stderr.close()
        self.command('background')
        self.ssh()
        with self.ftp() as ftp: self.assertIn('still-connected.txt', ftp.nlst())

    def test_services_can_start_during_library_refresh_and_survive_delayed_hide(self):
        self.prepare_scanner()
        self.command('press refresh-library')
        self.start('ssh'); self.start('ftp')
        self.ssh()
        (self.root / 'finish-scan').touch()
        self.command('wait 500')
        self.assertIn('Library refresh finished', self.ui_text())
        self.command('hide')
        self.ssh()
        with self.ftp() as ftp:
            ftp.storbinary('STOR after-refresh.txt', io.BytesIO(b'connections preserved'))
        self.assertEqual((self.share / 'after-refresh.txt').read_bytes(), b'connections preserved')
        self.command('show')

    def test_running_settings_locked_and_other_tab_keyboard_keeps_ssh_alive(self):
        self.start('ssh')
        before=(self.root/'easy-connect.conf').read_bytes()
        self.command('press settings'); self.command('press ssh-password')
        self.assertEqual((self.root/'easy-connect.conf').read_bytes(),before)
        self.tab('ftp'); self.command('press settings'); self.command('press ftp-port'); self.command('hide')
        self.command(f'key {self.new_port}')
        self.assertIn(f'ftp_port={self.new_port}',(self.root/'easy-connect.conf').read_text())
        self.ssh()

    def test_anonymous_then_password_setup_from_ui(self):
        (self.root/'state/ftp-password.hash').unlink()
        self.tab('ftp'); self.command('press settings'); self.command('press ftp-anonymous'); self.start('ftp')
        with self.ftp('anonymous','unused') as ftp:
            ftp.storbinary('STOR anonymous.txt',io.BytesIO(b'no password required'))
        self.assertEqual((self.share/'anonymous.txt').read_bytes(),b'no password required')
        self.stop('ftp'); self.command('press settings'); self.command('press ftp-password')
        self.command('press ftp-set-password'); self.command('key '+self.password); self.command('key '+self.password)
        self.start('ftp')
        with self.ftp() as ftp: self.assertIn('anonymous.txt',ftp.nlst())
        with self.assertRaises(ftplib.error_perm):
            with self.ftp('anonymous','unused'): self.fail('Anonymous login accepted in password mode')

    def test_background_and_hide_keep_both_daemons_running(self):
        self.start('ssh'); self.start('ftp')
        for event in ('hide', 'background'):
            for resume in ('show', 'foreground', 'activate'):
                with self.subTest(event=event, resume=resume):
                    self.command(event)
                    self.ssh()
                    with self.ftp() as ftp: self.assertEqual(Path(ftp.pwd()).resolve(), self.share.resolve())
                    self.command(resume)
                    for tab in ('ssh', 'ftp'):
                        self.tab(tab)
                        self.assertIn('RUNNING', self.ui_text())
        self.stop('ssh'); self.stop('ftp')
        self.assert_closed(self.ssh_port); self.assert_closed(self.ftp_port)

    def test_home_keeps_both_daemons_running_and_refreshes_library(self):
        self.start('ssh'); self.start('ftp')
        scanner = self.root / 'scanner.app'
        result = self.root / 'exit-scan-result'
        uploaded = self.share / 'last-upload.txt'
        scanner.write_text(f'#!{sys.executable}\nimport socket,json\nfrom pathlib import Path\n'
            f'ports={self.ssh_port,self.ftp_port!r}\n'
            'open_ports=[]\n'
            'for port in ports:\n'
            ' with socket.socket() as sock:\n'
            '  open_ports.append(sock.connect_ex(("127.0.0.1",port))==0)\n'
            f'Path({str(result)!r}).write_text(json.dumps([open_ports,Path({str(uploaded)!r}).read_text()]))\n'
            'print("Scan finished",flush=True)\n')
        scanner.chmod(0o755)
        with self.ftp() as ftp:
            ftp.storbinary('STOR last-upload.txt',io.BytesIO(b'uploaded before exit'))
        self.command('press home')
        self.assertEqual(self.process.wait(timeout=10), 0)
        wait_exit_scan(self.root)
        import json
        self.assertEqual(json.loads(result.read_text()), [[True, True], 'uploaded before exit'])
        self.ssh()
        with self.ftp() as ftp: self.assertIn('last-upload.txt', ftp.nlst())
        self.close_ui(stop=False)
        self.open_ui()
        self.tab('ssh'); self.assertIn('RUNNING', self.ui_text())
        self.tab('ftp'); self.assertIn('RUNNING', self.ui_text())
        self.stop('ssh'); self.assert_closed(self.ssh_port)
        with self.ftp() as ftp: self.assertIn('last-upload.txt', ftp.nlst())
        self.stop('ftp'); self.assert_closed(self.ftp_port)

    def test_home_preserves_existing_ssh_session_and_in_progress_ftp_upload(self):
        self.start('ssh'); self.start('ftp')
        user=pwd.getpwuid(os.geteuid()).pw_name
        client=subprocess.Popen(['ssh','-F','/dev/null','-p',str(self.ssh_port),'-i',str(self.key),
            '-o','IdentityAgent=none','-o','IdentitiesOnly=yes','-o','BatchMode=yes',
            '-o','StrictHostKeyChecking=no','-o',f'UserKnownHostsFile={self.root}/known_hosts',
            f'{user}@127.0.0.1','exec cat'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,text=True)
        def exchange(text):
            client.stdin.write(text+'\n'); client.stdin.flush()
            self.assertTrue(select.select([client.stdout],[],[],5)[0])
            self.assertEqual(client.stdout.readline(),text+'\n')
        try:
            exchange('before closing')
            with self.ftp() as ftp:
                with ftp.transfercmd('STOR across-home.txt') as data:
                    data.sendall(b'before home\n')
                    self.command('press home')
                    self.assertEqual(self.process.wait(timeout=10),0)
                    exchange('after closing')
                    data.sendall(b'after home\n')
                    self.close_ui(stop=False)
                    self.open_ui()
                    self.tab('ssh'); self.assertIn('RUNNING',self.ui_text())
                    exchange('after reopening')
                    data.sendall(b'after reopen\n')
                ftp.voidresp()
                self.assertIn('across-home.txt',ftp.nlst())
            self.assertEqual((self.share/'across-home.txt').read_bytes(),
                             b'before home\nafter home\nafter reopen\n')
        finally:
            client.stdin.close()
            if client.poll() is None: client.terminate(); client.wait(timeout=5)
            client.stdout.close(); client.stderr.close()

    def test_primary_action_reflects_each_services_state(self):
        before = (self.root / 'easy-connect.conf').read_bytes()
        for tab, port in (('ssh', self.ssh_port), ('ftp', self.ftp_port)):
            self.start(tab)
            self.assertIn('RUNNING', self.ui_text())
            self.stop(tab)
            self.assertIn('STOPPED', self.ui_text())
            self.assertIn('Start ' + tab.upper(), self.ui_text())
            self.assert_closed(port)
        self.assertEqual((self.root / 'easy-connect.conf').read_bytes(), before)

    def test_failed_ssh_start_keeps_ftp_running_and_can_recover(self):
        self.start('ftp')
        daemon = self.root / 'bin/dropbear'
        saved = self.root / 'bin/dropbear-saved'
        daemon.rename(saved)
        try:
            self.start('ssh')
            self.assertIn('STOPPED', self.ui_text())
            self.assertIn('missing executable', self.ui_text())
            with self.ftp() as ftp:
                ftp.storbinary('STOR survives-failed-ssh', io.BytesIO(b'FTP stays alive'))
        finally:
            saved.rename(daemon)
        self.start('ssh'); self.ssh()
        self.assertIn('RUNNING', self.ui_text())

    def test_ftp_running_settings_and_password_are_locked(self):
        self.start('ftp')
        before = (self.root / 'easy-connect.conf').read_bytes()
        password = (self.root / 'state/ftp-password.hash').read_bytes()
        self.command('press settings')
        for event in ('press ftp-anonymous', 'press ftp-port', 'press ftp-passive-min',
                    'press ftp-passive-max', 'press ftp-root', 'press ftp-set-password'):
            self.command(event)
            self.assertIn('Stop FTP to edit these settings.', self.ui_text())
        self.assertEqual((self.root / 'easy-connect.conf').read_bytes(), before)
        self.assertEqual((self.root / 'state/ftp-password.hash').read_bytes(), password)
        with self.ftp() as ftp:
            self.assertEqual(Path(ftp.pwd()).resolve(), self.share.resolve())

    def test_cli_both_rolls_back_ssh_when_ftp_start_fails(self):
        self.close_ui()
        config = self.root / 'easy-connect.conf'
        config.write_text(config.read_text().replace(f'ftp_root={self.share}', f'ftp_root={self.root}/missing'))
        controller = BINARY.with_name('easy-connect')
        result = subprocess.run([str(controller), '--root', str(self.root), 'serve', 'both'],
                                capture_output=True, text=True, timeout=10)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('ssh listening on', result.stdout)
        self.assertIn('FTP root must be an existing directory', result.stderr)
        self.assert_closed(self.ssh_port)
        self.assert_closed(self.ftp_port)
        runtime = Path(result.stdout.split('log ', 1)[1].split('/ssh.log', 1)[0])
        for name in ('authorized_keys', 'host_ed25519', 'password.hash', 'ftp-password.hash'):
            self.assertFalse((runtime / name).exists())

    @unittest.skipUnless(sys.platform.startswith('linux'), 'process ancestry requires Linux /proc')
    def test_crashed_ssh_listener_updates_status_and_leaves_ftp_running(self):
        self.start('ssh')
        status = subprocess.check_output([str(BINARY.with_name('easy-connect')), '--root', str(self.root), 'background-status'], text=True)
        owner = int(status.split('owner=')[1].split()[0])
        children = Path(f'/proc/{owner}/task/{owner}/children')
        # Supervisors lead their own process groups; the InkView helper does not.
        supervisor = [pid for pid in children.read_text().split()
                      if os.getpgid(int(pid)) == int(pid)]
        self.assertEqual(len(supervisor), 1)
        descendants = Path(f'/proc/{supervisor[0]}/task/{supervisor[0]}/children').read_text().split()
        self.assertEqual(len(descendants), 1)
        self.start('ftp')
        os.kill(int(descendants[0]), signal.SIGKILL)
        self.tab('ssh')
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            self.command('tick')
            if 'STOPPED' in self.ui_text(): break
            time.sleep(0.05)
        self.assertIn('STOPPED', self.ui_text())
        with self.ftp() as ftp:
            ftp.storbinary('STOR after-ssh-crash', io.BytesIO(b'FTP stays alive'))
        self.start('ssh'); self.ssh()

    def test_killed_ui_keeps_connections_and_reopened_ui_can_stop_them(self):
        self.start('ssh'); self.start('ftp')
        self.process.kill()
        self.process.wait(timeout=5)
        self.ssh()
        with self.ftp() as ftp:
            ftp.storbinary('STOR after-ui-kill.txt', io.BytesIO(b'still running'))
        self.close_ui(stop=False)
        self.open_ui()
        self.tab('ssh'); self.assertIn('RUNNING', self.ui_text())
        self.command('network'); self.command('tick')
        self.stop('ssh'); self.assert_closed(self.ssh_port)
        self.stop('ftp'); self.assert_closed(self.ftp_port)

    @unittest.skipUnless(sys.platform.startswith('linux'),'session descendant cleanup requires Linux')
    def test_stop_ssh_closes_active_session_and_keeps_ftp_running(self):
        self.start('ssh'); self.start('ftp')
        user=pwd.getpwuid(os.geteuid()).pw_name
        client=subprocess.Popen(['ssh','-F','/dev/null','-p',str(self.ssh_port),'-i',str(self.key),
            '-o','IdentityAgent=none','-o','IdentitiesOnly=yes','-o','BatchMode=yes',
            '-o','StrictHostKeyChecking=no','-o',f'UserKnownHostsFile={self.root}/known_hosts',
            f'{user}@127.0.0.1','printf "ready\\n"; exec sleep 120'],
            stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            ready,_,_=select.select([client.stdout],[],[],10)
            self.assertTrue(ready)
            self.assertEqual(client.stdout.readline(),'ready\n')
            self.stop('ssh')
            self.assertNotEqual(client.wait(timeout=10),0)
            with self.ftp() as ftp: self.assertEqual(Path(ftp.pwd()).resolve(),self.share.resolve())
        finally:
            if client.poll() is None: client.terminate(); client.wait(timeout=5)
            client.stdout.close(); client.stderr.close()

if __name__=='__main__': unittest.main()
