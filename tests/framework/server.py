"""The running test server as tests see it: console commands, database, accounts and characters."""
import base64
import os
import random
import secrets
import string
import urllib.error
import urllib.request
import xml.etree.ElementTree as ElementTree
from dataclasses import dataclass
from xml.sax.saxutils import escape

from framework import protocol, wait
from framework.stack import Stack, StackError

SOAP_USER, SOAP_PASSWORD = "NOVASOAP", "NOVASOAP"
REALM_OFFLINE = 2


class ConsoleError(Exception):
    """The server refused a console command."""


@dataclass(frozen=True)
class Account:
    name: str
    password: str


def srp_verifier(name, password, salt):
    """What acore_auth.account stores instead of the password (SRP6.cpp)."""
    n = int("894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7", 16)
    x = protocol.le_int(protocol.sha1(salt, protocol.sha1(f"{name}:{password}".upper().encode())))
    return protocol.le32(pow(7, x, n))


class Server:
    host = "127.0.0.1"

    def __init__(self, log=print):
        self.stack = Stack(log)
        self.log_dir = self.stack.log_dir
        self.auth_port = self.stack.ports["auth"]
        self.world_port = self.stack.ports["world"]
        self.soap_port = self.stack.ports["soap"]
        self._accounts = []

    # --- life cycle ---

    def start(self, fresh=False):
        self.stack.start_database(fresh)
        self._prepare_database()
        self.stack.start_worldserver()
        self._wait_for_worldserver()
        self.stack.start_authserver()
        self._wait_for_logins()
        server_log = (self.log_dir / "Server.log").read_text(errors="replace")
        if "mod-land-plots: loaded" not in server_log:
            raise StackError(f"mod-land-plots did not load, see {self.log_dir}/Server.log")

    def _prepare_database(self):
        """The realm's address, and the account that console() uses."""
        salt = os.urandom(32)
        verifier = srp_verifier(SOAP_USER, SOAP_PASSWORD, salt)
        self.query("auth", f"UPDATE realmlist SET address = '{self.host}', localAddress = '{self.host}', "
                           f"port = {self.world_port}")
        self.query("auth", f"INSERT INTO account (username, salt, verifier) VALUES ('{SOAP_USER}', X'{salt.hex()}', "
                           f"X'{verifier.hex()}') ON DUPLICATE KEY UPDATE salt = VALUES(salt), "
                           "verifier = VALUES(verifier)")
        self.query("auth", "REPLACE INTO account_access (id, gmlevel, RealmID) "
                           f"SELECT id, 3, -1 FROM account WHERE username = '{SOAP_USER}'")

    def _wait_for_worldserver(self):
        def ready():
            self.stack.check_alive("worldserver")
            try:
                return self.console("server info")
            except (OSError, ConsoleError):
                return False

        wait.until(ready, timeout=900, interval=2, message="the worldserver is up")

    def _wait_for_logins(self):
        def ready():
            self.stack.check_alive("worldserver")
            self.stack.check_alive("authserver")
            try:
                # The authserver rereads the realm list now and then, a login shows the current one.
                realms = protocol.WowClient(SOAP_USER, SOAP_PASSWORD, self.host, self.auth_port).login_auth()
                if not realms:
                    return False
                if realms[0]["flags"] & REALM_OFFLINE:
                    # The authserver marks every realm offline when it starts, after the worldserver had
                    # marked itself online. The game client cannot enter such a realm.
                    self.query("auth", f"UPDATE realmlist SET flag = flag & ~{REALM_OFFLINE}")
                    return False
                return realms[0]["address"].endswith(f":{self.world_port}")
            except (OSError, protocol.ClientError):
                return False

        wait.until(ready, timeout=120, interval=2, message="the server accepts logins")

    def stop(self):
        self.stack.down()

    # --- console and database ---

    def console(self, command):
        """Runs a command in the server console (without the dot) and returns its output."""
        body = ('<?xml version="1.0"?><SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" '
                'xmlns:ns1="urn:AC"><SOAP-ENV:Body><ns1:executeCommand><command>'
                f'{escape(command.removeprefix("."))}'
                '</command></ns1:executeCommand></SOAP-ENV:Body></SOAP-ENV:Envelope>')
        token = base64.b64encode(f"{SOAP_USER}:{SOAP_PASSWORD}".encode()).decode()
        request = urllib.request.Request(f"http://{self.host}:{self.soap_port}/", body.encode(),
                                         {"Authorization": "Basic " + token, "Content-Type": "text/xml"})
        try:
            with urllib.request.urlopen(request, timeout=30) as response:
                return ElementTree.fromstring(response.read()).findtext(".//result", "").strip()
        except urllib.error.HTTPError as error:
            fault = ElementTree.fromstring(error.read()).findtext(".//faultstring", str(error))
            raise ConsoleError(f"{command}: {fault.strip()}") from None

    def query(self, db, sql):
        """Rows of acore_<db> ("auth", "characters" or "world") as tuples of strings."""
        return self.stack.sql(f"acore_{db}", sql)

    # --- accounts and characters ---

    def create_account(self, gm=False):
        account = Account("NT" + secrets.token_hex(6).upper(), secrets.token_hex(6).upper())
        self.console(f"account create {account.name} {account.password}")
        self._accounts.append(account)
        # The server writes accounts in the background.
        self._wait_for_row(f"SELECT 1 FROM account WHERE username = '{account.name}'", f"account {account.name}")
        if gm:
            self.console(f"account set gmlevel {account.name} 3 -1")
            self._wait_for_row("SELECT 1 FROM account a JOIN account_access x ON x.id = a.id "
                               f"WHERE a.username = '{account.name}'", f"rights of {account.name}")
        return account

    def _wait_for_row(self, sql, what):
        wait.until(lambda: self.query("auth", sql), message=what)

    def delete_account(self, account):
        """Removes the account and its characters."""
        self.console(f"account delete {account.name}")
        self._accounts.remove(account)

    def delete_accounts(self):
        for account in list(self._accounts):
            self.delete_account(account)

    def session(self, account, client_class=protocol.WowClient):
        """A headless client of the account at the character screen."""
        client = client_class(account.name, account.password, self.host, self.auth_port)
        client.connect_world(client.login_auth()[0])
        return client

    def create_character(self, account):
        client = self.session(account)
        try:
            for attempt in range(5):    # a random name can be taken or reserved
                name = "T" + "".join(random.sample(string.ascii_lowercase, 9))
                try:
                    client.create_character(name)
                    return name
                except protocol.ClientError:
                    if attempt == 4:
                        raise
        finally:
            client.close()
