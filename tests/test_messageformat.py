import unittest

from icupoc import MessageFormat


class TestMessageFormat(unittest.TestCase):
    def test_simple_plural(self):
        """Test basic plural formatting."""
        pattern = "{count, plural, =0 {no items} =1 {one item} other {# items}}"
        fmt = MessageFormat(pattern, "en_US")

        self.assertEqual(fmt.format({"count": 0}), "no items")
        self.assertEqual(fmt.format({"count": 1}), "one item")
        self.assertEqual(fmt.format({"count": 5}), "5 items")

    def test_plural_with_offset(self):
        """Test plural formatting with offset."""
        pattern = (
            "{num_guests, plural, offset:1 "
            "=0 {{host} does not give a party.}"
            "=1 {{host} invites {guest} to the party.}"
            "=2 {{host} invites {guest} and one other person to the party.}"
            "other {{host} invites {guest} and # other people to the party.}}"
        )
        fmt = MessageFormat(pattern, "en_US")

        result = fmt.format({"num_guests": 0, "host": "Alice", "guest": "Bob"})
        self.assertEqual(result, "Alice does not give a party.")

        result = fmt.format({"num_guests": 1, "host": "Alice", "guest": "Bob"})
        self.assertEqual(result, "Alice invites Bob to the party.")

        result = fmt.format({"num_guests": 5, "host": "Alice", "guest": "Bob"})
        self.assertEqual(result, "Alice invites Bob and 4 other people to the party.")


if __name__ == "__main__":
    unittest.main()
