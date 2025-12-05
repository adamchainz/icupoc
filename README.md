# icupoc

Proof-of-concept ICU MessageFormat binding

Lightweight interface to [ICU `MessageFormat` interface](https://unicode-org.github.io/icu/userguide/format_parse/messages/), made as a proof-of-concept.

Requires ICU:

* **On macOS:** `brew install icu4c`
   
* **On Ubuntu/Debian:** `apt-get install libicu-dev`

## Usage examples

### Basic Pluralization

```python
from icupoc import MessageFormat

# English plurals
pattern = "{count, plural, one {# file} other {# files}}"
fmt = MessageFormat(pattern, "en_US")

print(fmt.format({"count": 1}))  # "1 file"
print(fmt.format({"count": 5}))  # "5 files"
```

### Plural with Offset

Great for social messages like "You and X others":

```python
pattern = (
    "{num_guests, plural, offset:1 "
    "=0 {{host} does not give a party.}"
    "=1 {{host} invites {guest} to the party.}"
    "=2 {{host} invites {guest} and one other person to the party.}"
    "other {{host} invites {guest} and # other people to the party.}}"
)
fmt = MessageFormat(pattern, "en_US")

print(fmt.format({"num_guests": 0, "host": "Alice", "guest": "Bob"}))
# "Alice does not give a party."

print(fmt.format({"num_guests": 1, "host": "Alice", "guest": "Bob"}))
# "Alice invites Bob to the party."

print(fmt.format({"num_guests": 5, "host": "Alice", "guest": "Bob"}))
# "Alice invites Bob and 4 other people to the party."
```

## Run the tests

```
$ uv run -m unittest
Bytecode compiled 1 file in 39ms
..
----------------------------------------------------------------------
Ran 2 tests in 0.000s

OK
```
