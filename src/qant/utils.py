import pandas as pd

def validate_index_is_date(data: (pd.DataFrame | pd.Series)):

    is_dt = isinstance(data.index, pd.DatetimeIndex)

    if not is_dt:
        raise TypeError("Index must be of datetimeindex.")


