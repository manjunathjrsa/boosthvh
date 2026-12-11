"""User-supplied display-name associations for diagnostics."""


def diagnostic_names(name):
    if name.casefold() in ('night1717', 'darkniger'):
        return ('NIGHT1717', 'darkniger')
    return (name,)
