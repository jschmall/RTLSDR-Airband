The configuration of RTLSDR-Airband is a set of variables. You assign a value to
each variable:

```text
some_integer_variable = 5;
floating_point_variable = -3.5;
string_variable = "this is text";
boolean_variable = true;
```

These are scalar variables. There are also two types of compound variables,
lists and groups.

A list is a sequence of values in a specified order. Put it in parentheses:

```text
my_list = ( 5, 10, 15, "text" );
```

A group is a set of variables, and each variable has a name and a value. The
order is not important. Put it in braces:

```text
my_group: {
  integer_variable = 0;
  text_variable = "some text";
  boolean_variable = false;
};
another_group: {
  integer_variable = -5;
  list_variable = ( 0, 1, 2 );
};
```

"Group" is the name that the libconfig library uses. The other pages of this
manual call a group a **section**, and the variables in it **settings**.

A list can contain groups. The elements of a list, also the groups, have no
name:

```text
a_list_of_groups_and_scalars = (
  -1,
  {
    some_var = 3;
  },
  {
    another_var = "hello";
    one_more = 10;
  }
);
```

This example shows a list with comments in it:

```text
a_list_of_groups = (
# no group name before opening brace
  {
    some_var = 3;
    some_bool = true;
  },
# no group name here as well
  {
    another_var = "hello"; /* some comment here */
    one_more = 10;
//  this_var_is_commented_out = 0;
  }
);
```

A full configuration has groups in lists, and lists in groups. Obey these rules:

* You can use a colon `:` as an alternative to the equal sign `=`.
* Put a semicolon `;` at the end of each assignment of a scalar or a compound
  variable.
* Put a comma between the elements of a list.
* Do not put a comma after the last element of a list, before the closing
  parenthesis.
* You can use as many spaces and new lines as you want.
* You can use three types of comments:
  * Script-style comments. The program ignores all text from a `#` character to
    the end of the line.
  * C-style comments. The program ignores all text between `/*` and `*/`, also
    if the text has more than one line.
  * C++-style comments. The program ignores all text from `//` to the end of the
    line.

Next, read [[General configuration file structure]].
